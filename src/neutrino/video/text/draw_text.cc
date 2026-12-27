//
// Created by igor on 06/12/2026.
//

#include <neutrino/video/text/draw_text.hh>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/draw_picture.hh>

#include "services/service_access.hh"
#include "video/painter/camera_projection.hh"
#include "video/painter/draw_common.hh"
#include "video/text/fonts_manager.hh"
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

        rect draw_laid_out(const loaded_font& font, const detail::text_layout& layout, point origin,
                           const text_params& params) {
            const quad_params quad{.scale = params.scale, .tint = params.color};
            for_each_glyph(layout, [&](std::size_t glyph, point at) {
                draw_picture(point{origin.x + at.x, origin.y + at.y}, atlas_address(font.atlas, glyph), quad);
            });
            return layout_box(layout, origin);
        }
    }

    rect draw_text(const point& position, std::string_view text, font_id font, const text_params& params) {
        (void) detail::drawing::gpu_target_draws("draw_text");
        const loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, std::nullopt);
        return draw_laid_out(f, layout, {block_left(position.x, layout.size.width, params.align), position.y},
                             params);
    }

    rect draw_text(const rect& box, std::string_view text, font_id font, const text_params& params) {
        (void) detail::drawing::gpu_target_draws("draw_text");
        const loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, box.w);
        return draw_laid_out(f, layout, {box.x, box.y}, params);
    }

    namespace {
        // Blit the glyphs of @p layout into @p target, the block's top-left at @p origin: the
        // formula draw_text's quads use (the glyph's colour and alpha times params.color,
        // blended over the target as SDL_BLENDMODE_BLEND does), scaled by nearest neighbour.
        // @p caller names the public function in errors.
        void render_laid_out(image& target, loaded_font& f, const detail::text_layout& layout, point origin,
                             const text_params& params, const char* caller) {
            const std::string who = std::string(caller) + ":";
            ENFORCE(f.pixels != nullptr && f.pixels->places.size() == f.glyph_props.size(), who,
                    "the font keeps no glyph pixels");
            for (auto& page : f.pixels->pages) {
                for (const auto& r : {page.set_color_mod(params.color), page.set_alpha_mod(params.color.a),
                                      page.set_blend_mode(sdlpp::blend_mode::blend)}) { // sdlpp-ok: CPU blit
                    if (!r) {
                        THROW_RUNTIME(who, r.error());
                    }
                }
            }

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
        render_laid_out(target, f, layout, {block_left(position.x, layout.size.width, params.align), position.y},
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
        render_laid_out(*picture, f, layout, {-box.x, 0}, white, "text_mask");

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
