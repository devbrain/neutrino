//
// Created by igor on 06/12/2026.
//

#include <neutrino/video/text/draw_text.hh>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/draw_picture.hh>

#include "services/service_access.hh"
#include "video/painter/camera_projection.hh"
#include "video/painter/composite_draw.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/draw_picture_exact.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/onyx_scalable_font.hh"
#include "video/text/text_layout_engine.hh"

namespace neutrino {
    namespace {
        // The left edge of a block @p width wide, held at @p x as @p align says.
        [[nodiscard]] int block_left(int x, int width, text_align align) noexcept {
            switch (align) {
                case text_align::center:
                    return x - width / 2;
                case text_align::right:
                    return x - width;
                case text_align::left:
                    break;
            }
            return x;
        }

        // Where the lines sit, the block's top-left at @p origin: the leftmost line's start to
        // the rightmost line's end, all lines tall.
        [[nodiscard]] rect layout_box(const detail::text_layout& layout, point origin) noexcept {
            int left = layout.lines.front().x;
            int right = left + layout.lines.front().range.width;
            for (const auto& line : layout.lines) {
                left = std::min(left, line.x);
                right = std::max(right, line.x + line.range.width);
            }
            return {origin.x + left, origin.y, right - left, layout.size.height};
        }

        // Every glyph drawn, with the top-left of its picture relative to the block.
        template<typename F>
        void for_each_glyph(const detail::text_layout& layout, F&& f) {
            for (const auto& line : layout.lines) {
                for (const auto& c : line.chars) {
                    if (c.glyph) {
                        f(*c.glyph, c.picture);
                    }
                }
            }
        }

        // The largest size a font is drawn at besides its own: past it, the glyphs of that size, or
        // the font's own when they are larger, are scaled the rest.
        constexpr int largest_drawn_size = 512;

        // How an antialiased scalable font's scaled text is drawn: from its face drawn at @ref size,
        // or from its own glyphs when there is none; each picture @ref fx by @ref fy times its
        // pixels -- 1 by 1, unless the size was capped or the target magnifies one axis more than
        // the other.
        struct scaled_drawing {
            std::optional <int> size;
            float fx = 1.0f;
            float fy = 1.0f;
        };

        // Whether @p f's text is drawn again at the size it is scaled to: an antialiased scalable
        // font's is; bitmap and 1-bit glyphs keep their pixels, scaled.
        [[nodiscard]] bool drawn_at_scaled_size(const loaded_font& f) noexcept {
            return f.face != nullptr && f.face->antialiased();
        }

        // How @p f's text at @p scale is drawn on pixels @p kx by @p ky times render space: nullopt
        // when it is drawn as before -- not scaled, or on a target that shows no pixels. The size is
        // the font's times the scale of the more magnified axis, rounded to a whole pixel.
        // ENFORCE: the scale is finite.
        [[nodiscard]] std::optional <scaled_drawing> scaled_drawing_of(const loaded_font& f, float scale, float kx,
                                                                       float ky) {
            ENFORCE(std::isfinite(scale), "text_params.scale must be finite, got", scale);
            const float k = std::max(kx, ky);
            if (!(kx > 0.0f && ky > 0.0f) || !std::isfinite(k) || scale * k == 1.0f) {
                return std::nullopt;
            }
            const double wanted = static_cast <double>(f.pixel_size) * scale * k;
            const double rounded = std::floor(wanted + 0.5);
            // Glyphs drawn at @p pixels: as they are when that is the size wanted, rounded; else
            // scaled the rest.
            const auto drawn = [&](std::optional <int> size, double pixels) {
                const float rest = rounded == pixels ? 1.0f : static_cast <float>(wanted / pixels);
                return scaled_drawing{size, rest * kx / k, rest * ky / k};
            };
            const double own = f.pixel_size;
            if (rounded == own || (rounded > largest_drawn_size && own >= largest_drawn_size)) {
                return drawn(std::nullopt, own);
            }
            const int size = static_cast <int>(std::clamp(rounded, 1.0, static_cast <double>(largest_drawn_size)));
            return drawn(size, size);
        }

        // Glyphs as drawn: a font's own, or one of its sizes.
        struct glyph_source {
            const font_properties* props = nullptr;
            const std::vector <glyph_properties>* glyphs = nullptr;
            glyph_pixels* pixels = nullptr;
        };

        [[nodiscard]] glyph_source own_glyphs(loaded_font& f) noexcept {
            return {&f.font_props, &f.glyph_props, f.pixels.get()};
        }

        [[nodiscard]] glyph_source sized_source(sized_glyphs& s) noexcept {
            return {&s.font_props, &s.glyph_props, s.pixels.get()};
        }

        [[nodiscard]] float whole_pixel(float v) noexcept {
            return std::floor(v + 0.5f);
        }

        // Where render space lies on a target's pixels: render x is pixel x0 + x * kx, render y
        // pixel y0 + y * ky.
        struct on_pixels {
            float x0 = 0.0f;
            float y0 = 0.0f;
            float kx = 1.0f;
            float ky = 1.0f;
        };

        // The bound target's, while its presentation is on.
        [[nodiscard]] on_pixels bound_on_pixels() {
            const auto m = detail::pixel_mapping::of_bound_target();
            const fpoint origin = m.origin();
            return {origin.x, origin.y, m.scale_x, m.scale_y};
        }

        // The render length SDL draws as @p pixels whole pixels, @p k pixels a unit: the one
        // nearest pixels / k whose product with k (in float, as SDL takes it) reaches @p pixels
        // -- what the software renderer, which truncates the product, needs.
        [[nodiscard]] float render_length(float pixels, float k) noexcept {
            const float away = pixels < 0.0f ? -std::numeric_limits <float>::infinity()
                                             : std::numeric_limits <float>::infinity();
            float v = pixels / k;
            while (std::abs(v * k) < std::abs(pixels)) {
                v = std::nextafter(v, away);
            }
            return v;
        }

        // Every glyph of @p layout drawn from @p source, with where its picture lies on the
        // target's pixels: the block's top-left at @p origin in render space, render space on the
        // pixels as @p m says. Pens and baselines are the layout's, before rounding (the font's own
        // baseline, @p baseline, at @p scale); each picture lies on whole pixels.
        template<typename F>
        void for_each_placed_glyph(const detail::text_layout& layout, point origin, float scale, int baseline,
                                   const glyph_source& source, const scaled_drawing& how, const on_pixels& m, F&& f) {
            for (const auto& line : layout.lines) {
                const float line_baseline = m.y0 + (static_cast <float>(origin.y + line.top)
                                                    + static_cast <float>(baseline) * scale) * m.ky;
                for (const auto& c : line.chars) {
                    if (!c.glyph) {
                        continue;
                    }
                    const auto& place = source.pixels->places[*c.glyph];
                    if (place.picture.w <= 0 || place.picture.h <= 0) {
                        continue; // an empty glyph only advances the pen
                    }
                    const glyph_properties& g = (*source.glyphs)[*c.glyph];
                    const float pen = m.x0 + (static_cast <float>(origin.x) + c.pen_x) * m.kx;
                    const int below_baseline = g.y_offset - source.props->baseline;
                    const float w = static_cast <float>(place.picture.w) * how.fx;
                    const float h = static_cast <float>(place.picture.h) * how.fy;
                    f(*c.glyph, render_rect{whole_pixel(pen + static_cast <float>(g.bearing_x) * how.fx),
                                            whole_pixel(line_baseline + static_cast <float>(below_baseline) * how.fy),
                                            std::max(1.0f, whole_pixel(w)), std::max(1.0f, whole_pixel(h))});
                }
            }
        }

        rect draw_laid_out(font_id font, loaded_font& f, const detail::text_layout& layout, point origin,
                           const text_params& params) {
            if (drawn_at_scaled_size(f)) {
                const on_pixels m = bound_on_pixels();
                if (const auto how = scaled_drawing_of(f, params.scale, m.kx, m.ky)) {
                    auto& fonts = require_fonts_manager();
                    glyph_source source = own_glyphs(f);
                    atlas_id atlas = f.atlas;
                    if (how->size) {
                        sized_glyphs& sized = fonts.sized(font, *how->size);
                        source = sized_source(sized);
                        atlas = fonts.upload(font, sized);
                    }
                    for_each_placed_glyph(layout, origin, params.scale, f.font_props.baseline, source, *how, m,
                                          [&](std::size_t glyph, const render_rect& px) {
                                              detail::draw_picture_exact(
                                                  {render_length(px.x - m.x0, m.kx), render_length(px.y - m.y0, m.ky),
                                                   render_length(px.w, m.kx), render_length(px.h, m.ky)},
                                                  atlas_address(atlas, glyph), params.color, "draw_text");
                                          });
                    return layout_box(layout, origin);
                }
            }
            const quad_params quad{.scale = params.scale, .tint = params.color};
            for_each_glyph(layout, [&](std::size_t glyph, point at) {
                draw_picture(point{origin.x + at.x, origin.y + at.y}, atlas_address(f.atlas, glyph), quad);
            });
            return layout_box(layout, origin);
        }
    }

    rect draw_text(const point& position, std::string_view text, font_id font, const text_params& params) {
        (void) detail::drawing::gpu_target_draws("draw_text");
        loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, std::nullopt);
        return draw_laid_out(font, f, layout, {block_left(position.x, layout.size.width, params.align), position.y},
                             params);
    }

    rect draw_text(const rect& box, std::string_view text, font_id font, const text_params& params) {
        (void) detail::drawing::gpu_target_draws("draw_text");
        loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, box.w);
        return draw_laid_out(font, f, layout, {box.x, box.y}, params);
    }

    namespace {
        // Sets on @p pixels' pages the formula draw_text's quads use: the glyph's colour and alpha
        // times @p tint, blended over the target as SDL_BLENDMODE_BLEND does.
        void tint_pages(glyph_pixels& pixels, const color& tint, const std::string& who) {
            for (auto& page : pixels.pages) {
                for (const auto& r : {page.set_color_mod(tint), page.set_alpha_mod(tint.a),
                                      page.set_blend_mode(sdlpp::blend_mode::blend)}) { // sdlpp-ok: CPU blit
                    if (!r) {
                        THROW_RUNTIME(who, r.error());
                    }
                }
            }
        }

        // A pixel coordinate as an int, held in a range no realistic image leaves.
        [[nodiscard]] int to_pixel(float v) noexcept {
            constexpr float limit = 1 << 30;
            return static_cast <int>(std::clamp(v, -limit, limit));
        }

        // Blit the glyphs of @p layout into @p target, the block's top-left at @p origin, as
        // draw_text draws them on a target without a logical presentation: tinted by params.color
        // (tint_pages), an antialiased scalable font's scaled text drawn again at its size, other
        // glyphs scaled by nearest neighbour. @p caller names the public function in errors.
        void render_laid_out(image& target, font_id font, loaded_font& f, const detail::text_layout& layout,
                             point origin, const text_params& params, const char* caller) {
            const std::string who = std::string(caller) + ":";
            ENFORCE(f.pixels != nullptr && f.pixels->places.size() == f.glyph_props.size(), who,
                    "the font keeps no glyph pixels");
            if (drawn_at_scaled_size(f)) {
                if (const auto how = scaled_drawing_of(f, params.scale, 1.0f, 1.0f)) {
                    glyph_source source = own_glyphs(f);
                    if (how->size) {
                        source = sized_source(require_fonts_manager().sized(font, *how->size));
                    }
                    // Past the largest size, the rest is scaled with the font's filter, as on the GPU.
                    const auto filter = f.face->options().filter == texture_filter::linear
                                            ? sdlpp::scale_mode::linear    // sdlpp-ok: CPU blit
                                            : sdlpp::scale_mode::nearest;  // sdlpp-ok: CPU blit
                    tint_pages(*source.pixels, params.color, who);
                    for_each_placed_glyph(layout, origin, params.scale, f.font_props.baseline, source, *how, {},
                                          [&](std::size_t glyph, const render_rect& at) {
                                              const auto& place = source.pixels->places[glyph];
                                              const image& page = source.pixels->pages[place.page];
                                              const rect dst{to_pixel(at.x), to_pixel(at.y), to_pixel(at.w),
                                                             to_pixel(at.h)};
                                              const bool as_drawn = dst.w == place.picture.w
                                                                    && dst.h == place.picture.h;
                                              const auto r = as_drawn
                                                  ? page.blit_to(target, place.picture, point{dst.x, dst.y})
                                                  : page.blit_scaled_to(target, place.picture, dst, filter);
                                              if (!r) {
                                                  THROW_RUNTIME(who, r.error());
                                              }
                                          });
                    return;
                }
            }
            tint_pages(*f.pixels, params.color, who);

            for_each_glyph(layout, [&](std::size_t glyph, point at) {
                const auto& place = f.pixels->places[glyph];
                if (place.picture.w <= 0 || place.picture.h <= 0) {
                    return; // an empty glyph only advances the pen
                }
                const image& page = f.pixels->pages[place.page];
                const point dst{origin.x + at.x, origin.y + at.y};
                if (params.scale == 1.0f) {
                    if (const auto r = page.blit_to(target, place.picture, dst); !r) {
                        THROW_RUNTIME(who, r.error());
                    }
                    return;
                }
                // Sized as draw_picture sizes a snapped quad.
                const auto extent = [&](int v) {
                    return std::max(1, static_cast <int>(std::lround(static_cast <float>(v) * params.scale)));
                };
                const rect scaled{dst.x, dst.y, extent(place.picture.w), extent(place.picture.h)};
                if (const auto r = page.blit_scaled_to(target, place.picture, scaled,
                                                       sdlpp::scale_mode::nearest); !r) { // sdlpp-ok: CPU blit
                    THROW_RUNTIME(who, r.error());
                }
            });
        }
    }

    void render_text(image& target, const point& position, std::string_view text, font_id font,
                     const text_params& params) {
        ENFORCE(target.width() > 0 && target.height() > 0, "render_text: the target image is empty");
        loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, std::nullopt);
        render_laid_out(target, font, f, layout, {block_left(position.x, layout.size.width, params.align), position.y},
                        params, "render_text");
    }

    bitmask text_mask(std::string_view text, font_id font, const text_params& params) {
        loaded_font& f = require_fonts_manager().get(font);
        text_params white = params;
        white.color = neutrino::color{255, 255, 255, 255};
        const auto layout = detail::layout_text(text, f, white, std::nullopt);

        // The layout box with the block's left edge at 0; its top-left is the mask's (0, 0).
        const rect box = layout_box(layout, {0, 0});
        bitmask mask(box.w, box.h);
        if (box.w <= 0 || box.h <= 0) {
            return mask;
        }

        auto picture = image::create_rgb(box.w, box.h, pixel_format::RGBA8888);
        if (!picture) {
            THROW_RUNTIME("text_mask:", picture.error());
        }
        if (const auto r = picture->fill(neutrino::color{0, 0, 0, 0}); !r) {
            THROW_RUNTIME("text_mask:", r.error());
        }
        render_laid_out(*picture, font, f, layout, {-box.x, 0}, white, "text_mask");

        // RGBA8888 is a packed format: each pixel is one 32-bit value, alpha its low byte.
        const auto bytes = std::as_const(*picture).pixels();
        const std::size_t pitch = picture->pitch();
        for (int y = 0; y < box.h; y++) {
            const std::uint8_t* row = bytes.data() + static_cast <std::size_t>(y) * pitch;
            for (int x = 0; x < box.w; x++) {
                std::uint32_t pixel = 0;
                std::memcpy(&pixel, row + static_cast <std::size_t>(x) * sizeof pixel, sizeof pixel);
                mask.set(x, y, (pixel & 0xFFu) >= 128);
            }
        }
        return mask;
    }

    namespace detail {
        // At the whole render pixel the camera puts @p position on, at the font's own size.
        rect draw_text(world_pos position, std::string_view text, font_id font, const text_params& params) {
            const render_pos at = projected(position);
            const point whole{static_cast <int>(std::lround(at.x)), static_cast <int>(std::lround(at.y))};
            return neutrino::draw_text(whole, text, font, params);
        }
    }
}
