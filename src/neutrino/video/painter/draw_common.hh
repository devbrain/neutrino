//
// Created by igor on 03/07/2026.
//

#pragma once

// What the painter's draw calls share (primitives, textures, pictures, and the old sprite layer's
// draw_sprite in world/draw_sheet_sprite.cc): the DRAW_CHECK contract, the painter state a call reads, pixel snapping, tint,
// and the flipped geometry of a picture drawn through textured triangles. Internal.

#include <neutrino/geometry_types.hh>
#include <neutrino/video/alpha_mode.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/texture/texture.hh>
#include <failsafe/exception.hh>
#include <failsafe/logger.hh>
#include <sdlpp/video/renderer.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <utility>

#include "video/draw_failures.hh"

namespace neutrino::detail::drawing {
    namespace {
        // Turns an sdlpp result into the draw API's contract. Draws/setters: a failure is counted
        // and logged, rate-limited per call site (1st, 1001st, ...) so a broken renderer cannot
        // flood the log. Getters: a failure means the renderer itself is gone, so throw.
        // LINE is the DRAW_CHECK call site; two checks on one line share a counter. In an unnamed
        // namespace, so the call sites of each source file count apart.
        template<std::uint_least32_t LINE>
        struct call_site_checker {
            static inline std::uint32_t count = 0;

            static void run(const sdlpp::expected <void, std::string>& x) {
                if (x) [[likely]] {
                    return;
                }
                count_draw_failure();
                if (count++ % 1000 == 0) {
                    failsafe::logger::log_with_level <LOGGER_LEVEL_ERROR>(
                        LOGGER_DEFAULT_CATEGORY_STR, __FILE__, static_cast <int>(LINE), x.error());
                }
            }

            template<typename T>
            static T run(const sdlpp::expected <T, std::string>& x) {
                if (x) [[likely]] {
                    return *x;
                }
                THROW_DEFAULT(x.error());
            }
        };
    }

#define DRAW_CHECK(...) \
    ::neutrino::detail::drawing::call_site_checker <std::source_location::current().line()>::run(__VA_ARGS__)

    // The current scene's painter state, what every draw call reads. ENFORCE: a scene is
    // current (R48).
    [[nodiscard]] const painter_state& painter();

    // A textured draw is a painter call: it needs a scene too (R48), also when it turns out
    // to draw nothing.
    void require_scene();

    // Whether a draw call submits anything: false while the bound target discards drawing,
    // a layer's or a canvas's whose texture could not be made (painter.md §3.6). A draw
    // checks its arguments first, so a wrong one fails there too. ENFORCE: a scene is
    // current (R48), whatever the answer.
    [[nodiscard]] bool target_draws();

    // A textured draw's blend (R49): the painter's, in the form @p source's alpha mode
    // needs, set on the texture at the call -- a texture keeps no blend of its own.
    void blend_source(const texture& source);

    // Whether a primitive's SDL call reads the line style: sdlpp's draw_line and
    // draw_line_thick do, and draw_arrow and draw_cross through them.
    enum class reads_line : bool { no, yes };

    // The renderer, with the SDL state a primitive reads set from the current scene's
    // painter state (R48): colour @p c and the blend, and the line style when @p line says
    // the call reads it. Nothing is left from an earlier call; the renderer's own colour,
    // blend and line style are scratch.
    sdlpp::renderer& paint(const sdlpp::color& c, reads_line line = reads_line::no);

    // paint() for a call that reads the line style, with @p line instead of the painter
    // state's: a line at a world_pos, whose pattern the camera's zoom scales.
    sdlpp::renderer& paint(const sdlpp::color& c, const line_style& line);

    // Metrics are computed in float. Snapped (pixel_snap::logical) every value is rounded to a
    // whole pixel -- held exactly in a float, so output matches the old integer path pixel for
    // pixel. Unsnapped, the fraction reaches SDL.
    [[nodiscard]] bool snapping() noexcept;

    [[nodiscard]] inline float snap_coord(float v, bool snap) noexcept {
        return snap ? std::round(v) : v;
    }

    [[nodiscard]] inline render_pos snap_pos(render_pos p, bool snap) noexcept {
        return {snap_coord(p.x, snap), snap_coord(p.y, snap)};
    }

    [[nodiscard]] inline float scaled_offset(float value, float scale, bool snap) noexcept {
        return snap_coord(value * scale, snap);
    }

    [[nodiscard]] inline float scaled_extent(float value, float scale, bool snap) noexcept {
        return snap ? std::max(1.0f, std::round(value * scale)) : value * scale;
    }

    [[nodiscard]] inline render_pos as_render(const point& p) noexcept {
        return {static_cast <float>(p.x), static_cast <float>(p.y)};
    }

    [[nodiscard]] inline render_rect as_render(const rect& r) noexcept {
        return {static_cast <float>(r.x), static_cast <float>(r.y), static_cast <float>(r.w),
                static_cast <float>(r.h)};
    }

    // Snaps the EDGES, not x/y and w/h separately, so rectangles sharing an edge still meet.
    [[nodiscard]] inline sdlpp::rect <float> to_sdl(const render_rect& r, bool snap) noexcept {
        if (!snap) {
            return {r.x, r.y, r.w, r.h};
        }
        const float x0 = std::round(r.x);
        const float y0 = std::round(r.y);
        return {x0, y0, std::round(r.x + r.w) - x0, std::round(r.y + r.h) - y0};
    }

    // A point in a picture's own pixels.
    struct local_point {
        float x{0};
        float y{0};
    };

    // Where @p p of a @p width x @p height picture lands under @p flip (Tiled semantics).
    [[nodiscard]] local_point transform_local_tiled(local_point p, float width, float height,
                                                    flip_mode flip) noexcept;

    struct tiled_sprite_geometry {
        std::array <local_point, 4> corners;
        local_point anchor;
        local_point min;
        float width{0.0f};
        float height{0.0f};
        float pixel_width{1.0f};
        float pixel_height{1.0f};
    };

    // The flipped geometry of a @p width x @p height picture drawn with its pivot @p origin
    // (picture-local) at the draw position.
    [[nodiscard]] tiled_sprite_geometry build_tiled_geometry(float width, float height, local_point origin,
                                                             flip_mode flip, float scale, bool snap) noexcept;

    // Where a picture's pixels are on the GPU: its page texture, and a rect there.
    struct resolved_visual {
        const texture& page;
        rect src;
    };

    // The textured-geometry path, for diagonal flips. @p geometry is the whole picture's;
    // @p corners are where the top-left, top-right, bottom-right and bottom-left of @p src
    // land in it (transformed), so a cropped part keeps its place in the whole picture.
    sdlpp::expected <void, std::string> draw_sprite_diagonal(
        sdlpp::renderer& renderer,
        const texture& page,
        const rect& src,
        const tiled_sprite_geometry& geometry,
        const std::array <local_point, 4>& corners,
        render_pos position,
        float scale,
        float rotation,
        bool snap,
        const sdlpp::fcolor& colour);

    // Whether a repeat of a texture of @p size is drawn clamped instead (draw_geometry, R58): a
    // renderer that cannot wrap a side that is not a power of two clamps that side, which
    // changes the draw where a uv of @p vertices leaves 0..1 along it.
    [[nodiscard]] bool repeat_drawn_clamped(std::span <const vertex> vertices, dim size,
                                            bool renderer_wraps_npot) noexcept;

    // Drawing is logically const: the only texture state touched (tint) is restored.
    [[nodiscard]] sdlpp::texture& drawable(const texture& t) noexcept;

    // ENFORCE (painter.md §2.15): @p source is not the texture being drawn into, a layer's or
    // a canvas's own while it is bound. @p call names the draw call in the message.
    void require_not_target(const texture& source, const char* call);

    // The tint as a vertex colour, for the textured-geometry paths (painter.md §2.13): on a
    // premultiplied source the tint's alpha scales its colour too.
    [[nodiscard]] sdlpp::fcolor vertex_tint(const color& tint, alpha_mode mode) noexcept;

    // The renderer's texture address mode is shared state, read by every geometry draw;
    // SDL's default, automatic, repeats where a uv leaves 0..1. Set for one draw, and the
    // mode found is put back.
    class address_mode_scope {
        public:
            address_mode_scope(sdlpp::renderer& renderer, sdlpp::texture_address_mode mode);
            ~address_mode_scope();

            address_mode_scope(const address_mode_scope&) = delete;
            address_mode_scope& operator=(const address_mode_scope&) = delete;

        private:
            sdlpp::renderer& m_renderer;
            std::pair <sdlpp::texture_address_mode, sdlpp::texture_address_mode> m_found;
    };

    // Tint is per-texture state in SDL: apply it around one draw and put the neutral value
    // back, so a texture always rests at white / opaque. A white tint touches nothing.
    class tint_scope {
        public:
            tint_scope(const texture& t, const color& tint) noexcept;
            ~tint_scope();

            tint_scope(const tint_scope&) = delete;
            tint_scope& operator=(const tint_scope&) = delete;

        private:
            sdlpp::texture& m_texture;
            bool m_active;
    };
}
