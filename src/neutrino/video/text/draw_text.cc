//
// Created by igor on 06/12/2026.
//

#include <neutrino/video/text/draw_text.hh>

#include <algorithm>
#include <cmath>
#include <optional>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/draw_picture.hh>

#include "services/service_access.hh"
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
        detail::drawing::require_scene();
        const loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, std::nullopt);
        return draw_laid_out(f, layout, {block_left(position.x, layout.size.width, params.align), position.y},
                             params);
    }

    rect draw_text(const rect& box, std::string_view text, font_id font, const text_params& params) {
        detail::drawing::require_scene();
        const loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, box.w);
        return draw_laid_out(f, layout, {box.x, box.y}, params);
    }

    void render_text(image& target, const point& position, std::string_view text, font_id font,
                     const text_params& params) {
        ENFORCE(target.width() > 0 && target.height() > 0, "render_text: the target image is empty");
        loaded_font& f = require_fonts_manager().get(font);
        const auto layout = detail::layout_text(text, f, params, std::nullopt);
        ENFORCE(f.pixels.places.size() == f.glyph_props.size(), "render_text: the font keeps no glyph pixels");

        // The quads' blending: the glyph's colour and alpha times the tint, blended over the
        // target (SDL_BLENDMODE_BLEND).
        for (auto& page : f.pixels.pages) {
            for (const auto& r : {page.set_color_mod(params.color), page.set_alpha_mod(params.color.a),
                                  page.set_blend_mode(sdlpp::blend_mode::blend)}) { // sdlpp-ok: CPU blit
                if (!r) {
                    THROW_RUNTIME("render_text:", r.error());
                }
            }
        }

        const point origin{block_left(position.x, layout.size.width, params.align), position.y};
        for_each_glyph(layout, [&](std::size_t glyph, point at) {
            const auto& place = f.pixels.places[glyph];
            if (place.picture.w <= 0 || place.picture.h <= 0) {
                return; // an empty glyph only advances the pen
            }
            const image& page = f.pixels.pages[place.page];
            const point dst{origin.x + at.x, origin.y + at.y};
            if (params.scale == 1.0f) {
                if (const auto r = page.blit_to(target, place.picture, dst); !r) {
                    THROW_RUNTIME("render_text:", r.error());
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
                THROW_RUNTIME("render_text:", r.error());
            }
        });
    }
}
