//
// Created by igor on 03/07/2026.
//

#include <source_location>
#include <type_traits>
#include <neutrino/video/draw.hh>
#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>
#include <failsafe/exception.hh>
#include <sdlpp/video/renderer.hh>
#include <euler/complex/complex.hh>
#include <euler/angles/degree.hh>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <optional>

#include "services/service_access.hh"
#include "video/blend_mode_sdl.hh"
#include "video/flip_mode_sdl.hh"
#include "video/line_style_sdl.hh"
#include "video/draw_failures.hh"
#include "video/painter_state_stack.hh"
#include "video/painter_context.hh"

namespace neutrino {
    using detail::has_diagonal_flip;
    using detail::has_flip;
    using detail::to_sdl_flip;

    namespace {
// Total draw failures since startup; read through draw_failure_count().
        std::uint64_t g_draw_failures = 0;

        // Turns an sdlpp result into the draw API's contract. Draws/setters: a failure is counted
        // and logged, rate-limited per call site (1st, 1001st, ...) so a broken renderer cannot
        // flood the log. Getters: a failure means the renderer itself is gone, so throw.
        // LINE is the DRAW_CHECK call site; two checks on one line share a counter.
        template<std::uint_least32_t LINE>
        struct call_site_checker {
            static inline std::uint32_t count = 0;

            static void run(const sdlpp::expected <void, std::string>& x) {
                if (x) [[likely]] {
                    return;
                }
                ++g_draw_failures;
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

#define DRAW_CHECK(...) call_site_checker <std::source_location::current().line()>::run(__VA_ARGS__)

        // The current scene's painter state, what every draw call reads. ENFORCE: a scene is
        // current (R48).
        [[nodiscard]] const painter_state& painter() {
            return detail::painter_state_stack::instance().state();
        }

        // A textured draw is a painter call: it needs a scene too (R48), also when it turns out
        // to draw nothing.
        void require_scene() {
            (void) detail::painter_state_stack::instance();
        }

        // Whether a draw call submits anything: false while the bound target discards drawing,
        // a layer's or a canvas's whose texture could not be made (painter.md §3.6). A draw
        // checks its arguments first, so a wrong one fails there too. ENFORCE: a scene is
        // current (R48), whatever the answer.
        [[nodiscard]] bool target_draws() {
            require_scene();
            return !detail::target_discards();
        }

        // A textured draw's blend (R49): the painter's, in the form @p source's alpha mode
        // needs, set on the texture at the call -- a texture keeps no blend of its own.
        void blend_source(const texture& source) {
            const painter_state& s = painter();
            auto& native = const_cast <sdlpp::texture&>(source.native()); // sdlpp-ok: internal
            DRAW_CHECK(native.set_blend_mode(detail::to_sdl_blend(s.blend, source.alpha_mode())));
        }

        // Whether a primitive's SDL call reads the line style: sdlpp's draw_line and
        // draw_line_thick do, and draw_arrow and draw_cross through them.
        enum class reads_line : bool { no, yes };

        // The renderer, with the SDL state a primitive reads set from the current scene's
        // painter state (R48): colour @p c and the blend, and the line style when @p line says
        // the call reads it. Nothing is left from an earlier call; the renderer's own colour,
        // blend and line style are scratch.
        sdlpp::renderer& paint(const sdlpp::color& c, reads_line line = reads_line::no) {
            const painter_state& s = painter();
            auto& r = get_renderer();
            DRAW_CHECK(r.set_draw_color(c));
            DRAW_CHECK(r.set_draw_blend_mode(detail::to_sdl_blend(s.blend)));
            if (line == reads_line::yes) {
                DRAW_CHECK(r.set_line_style(detail::to_sdl_line(s.line)));
            }
            return r;
        }

        // Sprite metrics are computed in float. Snapped (pixel_snap::logical) every value is rounded
        // to a whole pixel -- held exactly in a float, so output matches the old integer path pixel
        // for pixel. Unsnapped, the fraction reaches SDL.
        [[nodiscard]] bool snapping() noexcept {
            return get_pixel_snap() == pixel_snap::logical;
        }

        [[nodiscard]] float snap_coord(float v, bool snap) noexcept {
            return snap ? std::round(v) : v;
        }

        [[nodiscard]] render_pos snap_pos(render_pos p, bool snap) noexcept {
            return {snap_coord(p.x, snap), snap_coord(p.y, snap)};
        }

        [[nodiscard]] float scaled_offset(float value, float scale, bool snap) noexcept {
            return snap_coord(value * scale, snap);
        }

        [[nodiscard]] float scaled_extent(float value, float scale, bool snap) noexcept {
            return snap ? std::max(1.0f, std::round(value * scale)) : value * scale;
        }

        struct local_point {
            float x{0};
            float y{0};
        };

        [[nodiscard]] local_point transform_local_tiled(local_point p, float width, float height,
                                                        flip_mode flip) noexcept {
            // Match Tiled orthogonal/isometric GID flags: diagonal first, then H/V.
            // The diagonal flag swaps bottom-left and top-right corners (x/y axis swap).
            if (has_flip(flip, flip_mode::diagonal)) {
                std::swap(p.x, p.y);
                std::swap(width, height);
            }
            if (has_flip(flip, flip_mode::horizontal)) {
                p.x = width - p.x;
            }
            if (has_flip(flip, flip_mode::vertical)) {
                p.y = height - p.y;
            }
            return p;
        }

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
        [[nodiscard]] tiled_sprite_geometry build_tiled_geometry(
            float width,
            float height,
            local_point origin,
            flip_mode flip,
            float scale,
            bool snap) noexcept {
            tiled_sprite_geometry result;
            result.corners = {
                transform_local_tiled({0.0f, 0.0f}, width, height, flip),
                transform_local_tiled({width, 0.0f}, width, height, flip),
                transform_local_tiled({width, height}, width, height, flip),
                transform_local_tiled({0.0f, height}, width, height, flip)
            };
            result.anchor = transform_local_tiled(origin, width, height, flip);

            auto min_x = result.corners[0].x;
            auto max_x = result.corners[0].x;
            auto min_y = result.corners[0].y;
            auto max_y = result.corners[0].y;
            for (const auto& corner : result.corners) {
                min_x = std::min(min_x, corner.x);
                max_x = std::max(max_x, corner.x);
                min_y = std::min(min_y, corner.y);
                max_y = std::max(max_y, corner.y);
            }

            result.min = {min_x, min_y};
            result.width = max_x - min_x;
            result.height = max_y - min_y;
            result.pixel_width = scaled_extent(result.width, scale, snap);
            result.pixel_height = scaled_extent(result.height, scale, snap);
            return result;
        }

        [[nodiscard]] float scaled_coordinate(
            float coordinate,
            float extent,
            float pixel_extent,
            float scale,
            bool snap) noexcept {
            if (coordinate <= 0.0f) {
                return 0.0f;
            }
            if (coordinate >= extent) {
                return pixel_extent;
            }
            return scaled_offset(coordinate, scale, snap);
        }

        [[nodiscard]] sdlpp::vertex make_sprite_vertex(
            local_point local,
            const tiled_sprite_geometry& geometry,
            const render_rect& dst,
            float scale,
            bool snap,
            sdlpp::uv_pos tex_coord,
            const sdlpp::fcolor& colour) noexcept {
            const auto x = scaled_coordinate(local.x - geometry.min.x, geometry.width, geometry.pixel_width, scale,
                                             snap);
            const auto y = scaled_coordinate(local.y - geometry.min.y, geometry.height, geometry.pixel_height, scale,
                                             snap);
            return sdlpp::vertex{
                .position = sdlpp::render_pos{dst.x + x, dst.y + y},
                .color = colour,
                .tex_coord = tex_coord
            };
        }

        // Where a visual's pixels are on the GPU: its picture's page texture, and the
        // visual's sub-rect moved from picture-local into page coordinates.
        struct resolved_visual {
            const texture& page;
            rect src;
        };

        [[nodiscard]] resolved_visual resolve_visual(const texture_registry& registry,
                                                     const sprite_sheet& sheet,
                                                     const sprite_visual& visual) {
            const auto [page, picture] = registry.get(sheet.atlas(), visual.picture);
            const auto& r = visual.texture_rect;
            return {page, rect{picture.x + r.x, picture.y + r.y, r.w, r.h}};
        }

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
            const sdlpp::fcolor& colour) {
            const auto texture_width = static_cast <float>(page.size().width);
            const auto texture_height = static_cast <float>(page.size().height);
            const float u0 = static_cast <float>(src.x) / texture_width;
            const float v0 = static_cast <float>(src.y) / texture_height;
            const float u1 = static_cast <float>(src.x + src.w) / texture_width;
            const float v1 = static_cast <float>(src.y + src.h) / texture_height;

            const auto anchor_x = scaled_coordinate(
                geometry.anchor.x - geometry.min.x,
                geometry.width,
                geometry.pixel_width,
                scale,
                snap);
            const auto anchor_y = scaled_coordinate(
                geometry.anchor.y - geometry.min.y,
                geometry.height,
                geometry.pixel_height,
                scale,
                snap);
            const render_rect dst{
                position.x - anchor_x,
                position.y - anchor_y,
                geometry.pixel_width,
                geometry.pixel_height
            };

            std::array <sdlpp::vertex, 4> vertices{
                make_sprite_vertex(corners[0], geometry, dst, scale, snap, {u0, v0}, colour),
                make_sprite_vertex(corners[1], geometry, dst, scale, snap, {u1, v0}, colour),
                make_sprite_vertex(corners[2], geometry, dst, scale, snap, {u1, v1}, colour),
                make_sprite_vertex(corners[3], geometry, dst, scale, snap, {u0, v1}, colour)
            };
            if (rotation != 0.0f) {
                // A 2D rotation is a unit complex: multiplying (dx,dy) by
                // polar(1, θ) gives (dx·cosθ - dy·sinθ, dx·sinθ + dy·cosθ) —
                // clockwise in screen space (y down), matching copy_ex on the
                // other path. Rotate each vertex about the anchor `position`.
                const auto rotor = euler::complex <float>::polar(1.0f, euler::degree <float>(rotation));
                const auto cx = position.x;
                const auto cy = position.y;
                for (auto& v : vertices) {
                    const auto rotated = euler::complex <float>(v.position.x - cx, v.position.y - cy) * rotor;
                    v.position.x = cx + rotated.real();
                    v.position.y = cy + rotated.imag();
                }
            }
            constexpr std::array <int, 6> indices{0, 1, 2, 0, 2, 3};

            return renderer.render_geometry(page.native(), vertices, indices);
        }

        sdlpp::expected <void, std::string> draw_visual_impl(
            const texture_registry& registry,
            const sprite_sheet& sheet,
            sprite_visual_id visual_id,
            render_pos position,
            flip_mode flip,
            float scale,
            float rotation) {
            ENFORCE(std::isfinite(scale) && scale > 0.0f, "sprite scale must be finite and greater than zero");
            ENFORCE(std::isfinite(rotation), "sprite rotation must be finite");

            const auto& visual = sheet.visual(visual_id);
            const auto resolved = resolve_visual(registry, sheet, visual);
            if (!target_draws()) {
                return {};
            }
            blend_source(resolved.page);
            auto& renderer = get_renderer();
            const bool snap = snapping();
            position = snap_pos(position, snap);

            if (has_diagonal_flip(flip)) {
                const auto geometry = build_tiled_geometry(
                    static_cast <float>(visual.texture_rect.w), static_cast <float>(visual.texture_rect.h),
                    local_point{static_cast <float>(visual.origin.x), static_cast <float>(visual.origin.y)},
                    flip, scale, snap);
                return draw_sprite_diagonal(renderer, resolved.page, resolved.src, geometry, geometry.corners,
                                            position, scale, rotation, snap, sdlpp::colors::f::white);
            }

            const auto dst_w = scaled_extent(static_cast <float>(visual.texture_rect.w), scale, snap);
            const auto dst_h = scaled_extent(static_cast <float>(visual.texture_rect.h), scale, snap);
            auto origin_x = scaled_offset(static_cast <float>(visual.origin.x), scale, snap);
            auto origin_y = scaled_offset(static_cast <float>(visual.origin.y), scale, snap);
            if (has_flip(flip, flip_mode::horizontal)) {
                origin_x = dst_w - origin_x;
            }
            if (has_flip(flip, flip_mode::vertical)) {
                origin_y = dst_h - origin_y;
            }

            const sdlpp::rect <float> dst{
                position.x - origin_x,
                position.y - origin_y,
                dst_w,
                dst_h
            };

            const bool rotate = rotation != 0.0f;
            return renderer.copy_ex(
                resolved.page.native(),
                std::optional <rect>{resolved.src},
                std::optional <sdlpp::rect <float>>{dst},
                static_cast <double>(rotation),
                // Pivot around the (flip-adjusted) visual origin; at 0 keep the
                // original nullopt center so no-rotation is byte-identical.
                rotate ? std::optional <sdlpp::point <float>>{sdlpp::point <float>{origin_x, origin_y}}
                       : std::optional <sdlpp::point <float>>{},
                to_sdl_flip(flip));
        }

        sdlpp::expected <void, std::string> draw_appearance_impl(
            const sprites_manager& manager,
            render_pos position,
            const sprite_appearance& appearance,
            const sprite_draw_params& params) {
            if (!appearance.visible || !appearance.visual.valid()) {
                return {};
            }

            return draw_visual_impl(
                require_texture_registry(),
                manager.get(appearance.visual.sheet),
                appearance.visual.visual,
                position,
                appearance.flip ^ params.flip,
                params.scale,
                params.rotation_degrees);
        }

        [[nodiscard]] render_pos as_render(const point& p) noexcept {
            return {static_cast <float>(p.x), static_cast <float>(p.y)};
        }

        [[nodiscard]] render_rect as_render(const rect& r) noexcept {
            return {static_cast <float>(r.x), static_cast <float>(r.y), static_cast <float>(r.w),
                    static_cast <float>(r.h)};
        }

        // Normalizes a corner-pair rectangle (either diagonal) to x/y/w/h.
        [[nodiscard]] render_rect from_corners(int x1, int y1, int x2, int y2) noexcept {
            return {static_cast <float>(std::min(x1, x2)), static_cast <float>(std::min(y1, y2)),
                    static_cast <float>(std::abs(x2 - x1)), static_cast <float>(std::abs(y2 - y1))};
        }

        // Snaps the EDGES, not x/y and w/h separately, so rectangles sharing an edge still meet.
        [[nodiscard]] sdlpp::rect <float> to_sdl(const render_rect& r, bool snap) noexcept {
            if (!snap) {
                return {r.x, r.y, r.w, r.h};
            }
            const float x0 = std::round(r.x);
            const float y0 = std::round(r.y);
            return {x0, y0, std::round(r.x + r.w) - x0, std::round(r.y + r.h) - y0};
        }

        // The circle rasterizer is integer-only, so circles always round (documented in draw.hh).
        [[nodiscard]] int whole(float v) noexcept {
            return static_cast <int>(std::lround(v));
        }
    }

    void set_draw_color(const sdlpp::color& c) {
        detail::painter_state_stack::instance().set_draw_color(c);
    }

    sdlpp::color get_draw_color() {
        return painter().draw_color;
    }

    void set_draw_blend_mode(blend_mode mode) {
        auto& p = detail::painter_state_stack::instance();
        if (detail::to_sdl_blend(mode) == sdlpp::blend_mode::invalid) { // sdlpp-ok: internal
            // A value outside the enum: counted, and the mode stays as it was.
            detail::count_draw_failure();
            LOG_ERROR("set_draw_blend_mode: not a blend mode:", static_cast <std::uint32_t>(mode));
            return;
        }
        p.set_blend(mode);
    }

    blend_mode get_draw_blend_mode() {
        return painter().blend;
    }

    void set_line_style(const line_style& style) {
        detail::painter_state_stack::instance().set_line(style);
    }

    line_style get_line_style() {
        return painter().line;
    }

    // --- Float render-space implementations -------------------------------------------------------
    // Every primitive below is implemented once, here, on floats; the integer overloads forward.
    // The overloads without a colour draw with the painter state's; one given is for that call
    // only, and the state does not change.

    namespace detail {
        void draw_point(render_pos p) {
            draw_point(p, painter().draw_color);
        }

        void draw_point(render_pos p, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            p = snap_pos(p, snapping());
            DRAW_CHECK(paint(c).draw_point(p.x, p.y));
        }

        void draw_line(render_pos a, render_pos b) {
            draw_line(a, b, painter().draw_color);
        }

        void draw_line(render_pos a, render_pos b, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(paint(c, reads_line::yes).draw_line(a.x, a.y, b.x, b.y));
        }

        void draw_line_aa(render_pos a, render_pos b) {
            draw_line_aa(a, b, painter().draw_color);
        }

        void draw_line_aa(render_pos a, render_pos b, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(paint(c).draw_line_aa(a.x, a.y, b.x, b.y));
        }

        void draw_line_thick(render_pos a, render_pos b, float w) {
            draw_line_thick(a, b, w, painter().draw_color);
        }

        void draw_line_thick(render_pos a, render_pos b, float w, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(paint(c, reads_line::yes).draw_line_thick(a.x, a.y, b.x, b.y, w));
        }

        void draw_line_dashed(render_pos a, render_pos b, float dash, float gap) {
            draw_line_dashed(a, b, dash, gap, painter().draw_color);
        }

        void draw_line_dashed(render_pos a, render_pos b, float dash, float gap, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(paint(c).draw_line_dashed(a.x, a.y, b.x, b.y, dash, gap));
        }

        void draw_line_dotted(render_pos a, render_pos b, float spacing) {
            draw_line_dotted(a, b, spacing, painter().draw_color);
        }

        void draw_line_dotted(render_pos a, render_pos b, float spacing, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            a = snap_pos(a, snap);
            b = snap_pos(b, snap);
            DRAW_CHECK(paint(c).draw_line_dotted(a.x, a.y, b.x, b.y, spacing));
        }

        void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle, float thickness) {
            draw_arrow(from, to, head_size, head_angle, thickness, painter().draw_color);
        }

        void draw_arrow(render_pos from, render_pos to, float head_size, float head_angle, float thickness,
                        const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            const bool snap = snapping();
            from = snap_pos(from, snap);
            to = snap_pos(to, snap);
            DRAW_CHECK(paint(c, reads_line::yes).draw_arrow(from.x, from.y, to.x, to.y, head_size, head_angle,
                                                            thickness));
        }

        void draw_cross(render_pos centre, float size, float thickness) {
            draw_cross(centre, size, thickness, painter().draw_color);
        }

        void draw_cross(render_pos centre, float size, float thickness, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            centre = snap_pos(centre, snapping());
            DRAW_CHECK(paint(c, reads_line::yes).draw_cross(centre.x, centre.y, size, thickness));
        }

        void draw_rect(const render_rect& r) {
            draw_rect(r, painter().draw_color);
        }

        void draw_rect(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).draw_rect(to_sdl(r, snapping())));
        }

        void draw_rect_fill(const render_rect& r) {
            draw_rect_fill(r, painter().draw_color);
        }

        void draw_rect_fill(const render_rect& r, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).fill_rect(to_sdl(r, snapping())));
        }

        void draw_circle(render_pos centre, float radius) {
            draw_circle(centre, radius, painter().draw_color);
        }

        void draw_circle(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).draw_circle(whole(centre.x), whole(centre.y), whole(radius)));
        }

        void draw_circle_fill(render_pos centre, float radius) {
            draw_circle_fill(centre, radius, painter().draw_color);
        }

        void draw_circle_fill(render_pos centre, float radius, const sdlpp::color& c) {
            if (!target_draws()) {
                return;
            }
            DRAW_CHECK(paint(c).fill_circle(whole(centre.x), whole(centre.y), whole(radius)));
        }

        void draw_sprite(render_pos position, const sprite_sheet& sheet, sprite_visual_id visual,
                         const sprite_draw_params& params) {
            require_scene();
            DRAW_CHECK(draw_visual_impl(require_texture_registry(), sheet, visual, position, params.flip,
                                        params.scale, params.rotation_degrees));
        }

        void draw_sprite(render_pos position, sprite_visual_ref visual, const sprite_draw_params& params) {
            require_scene();
            const auto& manager = require_sprites_manager();
            DRAW_CHECK(draw_visual_impl(require_texture_registry(), manager.get(visual.sheet), visual.visual,
                                        position, params.flip, params.scale, params.rotation_degrees));
        }

        void draw_sprite(render_pos position, const sprite_appearance& appearance,
                         const sprite_draw_params& params) {
            require_scene();
            if (!appearance.visible || !appearance.visual.valid()) {
                return;
            }
            DRAW_CHECK(draw_appearance_impl(require_sprites_manager(), position, appearance, params));
        }

        void draw_sprite(render_pos position, sprite_state_id state, const sprite_draw_params& params) {
            require_scene();
            const auto& manager = require_sprites_manager();
            DRAW_CHECK(draw_appearance_impl(manager, position, manager.appearance(state), params));
        }
    }

    // --- Points ---

    void draw_point(int x, int y) {
        detail::draw_point(as_render(point{x, y}));
    }

    void draw_point(int x, int y, const sdlpp::color& c) {
        detail::draw_point(as_render(point{x, y}), c);
    }

    void draw_point(const point& p) {
        detail::draw_point(as_render(p));
    }

    void draw_point(const point& p, const sdlpp::color& c) {
        detail::draw_point(as_render(p), c);
    }

    // --- Lines ---

    void draw_line(int x1, int y1, int x2, int y2) {
        detail::draw_line(as_render(point{x1, y1}), as_render(point{x2, y2}));
    }

    void draw_line(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_line(as_render(point{x1, y1}), as_render(point{x2, y2}), c);
    }

    void draw_line(const point& p1, const point& p2) {
        detail::draw_line(as_render(p1), as_render(p2));
    }

    void draw_line(const point& p1, const point& p2, const sdlpp::color& c) {
        detail::draw_line(as_render(p1), as_render(p2), c);
    }

    void draw_line(const line& l) {
        detail::draw_line(as_render(l.start()), as_render(l.end()));
    }

    void draw_line(const line& l, const sdlpp::color& c) {
        detail::draw_line(as_render(l.start()), as_render(l.end()), c);
    }

    // --- Rectangles ---

    void draw_rect(int x1, int y1, int x2, int y2) {
        detail::draw_rect(from_corners(x1, y1, x2, y2));
    }

    void draw_rect(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_rect(from_corners(x1, y1, x2, y2), c);
    }

    void draw_rect(const rect& r) {
        detail::draw_rect(as_render(r));
    }

    void draw_rect(const rect& r, const sdlpp::color& c) {
        detail::draw_rect(as_render(r), c);
    }

    void draw_rect_fill(int x1, int y1, int x2, int y2) {
        detail::draw_rect_fill(from_corners(x1, y1, x2, y2));
    }

    void draw_rect_fill(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_rect_fill(from_corners(x1, y1, x2, y2), c);
    }

    void draw_rect_fill(const rect& r) {
        detail::draw_rect_fill(as_render(r));
    }

    void draw_rect_fill(const rect& r, const sdlpp::color& c) {
        detail::draw_rect_fill(as_render(r), c);
    }

    // --- Sprites ---

    void draw_sprite(
        const point& position,
        const sprite_sheet& sheet,
        sprite_visual_id visual,
        const sprite_draw_params& params) {
        detail::draw_sprite(as_render(position), sheet, visual, params);
    }

    void draw_sprite(
        const point& position,
        sprite_visual_ref visual,
        const sprite_draw_params& params) {
        detail::draw_sprite(as_render(position), visual, params);
    }

    void draw_sprite(
        const rect& dst,
        sprite_visual_ref visual,
        flip_mode flip) {
        require_scene();
        if (!visual.valid() || dst.w <= 0 || dst.h <= 0) {
            return; // nothing to draw
        }
        const auto& manager = require_sprites_manager();
        const auto& sheet = manager.get(visual.sheet);
        const auto resolved = resolve_visual(require_texture_registry(), sheet, sheet.visual(visual.visual));
        if (!target_draws()) {
            return;
        }
        // Straight blit into the explicit destination: the caller has already rounded
        // both corners, so no origin/scale rounding here. Diagonal flip / rotation are
        // not supported on this path (H/V only).
        blend_source(resolved.page);
        DRAW_CHECK(get_renderer().copy_ex(
            resolved.page.native(),
            std::optional <rect>{resolved.src},
            std::optional <rect>{dst},
            0.0,
            std::optional <point>{},
            to_sdl_flip(flip)));
    }

    void draw_sprite(
        const point& position,
        const sprite_appearance& appearance,
        const sprite_draw_params& params) {
        detail::draw_sprite(as_render(position), appearance, params);
    }

    void draw_sprite(
        const point& position,
        sprite_state_id state,
        const sprite_draw_params& params) {
        detail::draw_sprite(as_render(position), state, params);
    }

    // --- Anti-aliased Lines ---

    void draw_line_aa(int x1, int y1, int x2, int y2) {
        detail::draw_line_aa(as_render(point{x1, y1}), as_render(point{x2, y2}));
    }

    void draw_line_aa(int x1, int y1, int x2, int y2, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(point{x1, y1}), as_render(point{x2, y2}), c);
    }

    void draw_line_aa(const point& p1, const point& p2) {
        detail::draw_line_aa(as_render(p1), as_render(p2));
    }

    void draw_line_aa(const point& p1, const point& p2, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(p1), as_render(p2), c);
    }

    void draw_line_aa(const line& l) {
        detail::draw_line_aa(as_render(l.start()), as_render(l.end()));
    }

    void draw_line_aa(const line& l, const sdlpp::color& c) {
        detail::draw_line_aa(as_render(l.start()), as_render(l.end()), c);
    }

    // --- Thick Lines ---

    void draw_line_thick(int x1, int y1, int x2, int y2, float w) {
        detail::draw_line_thick(as_render(point{x1, y1}), as_render(point{x2, y2}), w);
    }

    void draw_line_thick(int x1, int y1, int x2, int y2, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(point{x1, y1}), as_render(point{x2, y2}), w, c);
    }

    void draw_line_thick(const point& p1, const point& p2, float w) {
        detail::draw_line_thick(as_render(p1), as_render(p2), w);
    }

    void draw_line_thick(const point& p1, const point& p2, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(p1), as_render(p2), w, c);
    }

    void draw_line_thick(const line& l, float w) {
        detail::draw_line_thick(as_render(l.start()), as_render(l.end()), w);
    }

    void draw_line_thick(const line& l, float w, const sdlpp::color& c) {
        detail::draw_line_thick(as_render(l.start()), as_render(l.end()), w, c);
    }

    // --- Dashed Lines ---

    void draw_line_dashed(const point& p1, const point& p2, int dash, int gap) {
        detail::draw_line_dashed(as_render(p1), as_render(p2), static_cast <float>(dash), static_cast <float>(gap));
    }

    void draw_line_dashed(const point& p1, const point& p2, int dash, int gap, const sdlpp::color& c) {
        detail::draw_line_dashed(as_render(p1), as_render(p2), static_cast <float>(dash), static_cast <float>(gap),
                                 c);
    }

    void draw_line_dashed(const line& l, int dash, int gap) {
        draw_line_dashed(l.start(), l.end(), dash, gap);
    }

    void draw_line_dashed(const line& l, int dash, int gap, const sdlpp::color& c) {
        draw_line_dashed(l.start(), l.end(), dash, gap, c);
    }

    // --- Dotted Lines ---

    void draw_line_dotted(const point& p1, const point& p2, int spacing) {
        detail::draw_line_dotted(as_render(p1), as_render(p2), static_cast <float>(spacing));
    }

    void draw_line_dotted(const point& p1, const point& p2, int spacing, const sdlpp::color& c) {
        detail::draw_line_dotted(as_render(p1), as_render(p2), static_cast <float>(spacing), c);
    }

    void draw_line_dotted(const line& l, int spacing) {
        draw_line_dotted(l.start(), l.end(), spacing);
    }

    void draw_line_dotted(const line& l, int spacing, const sdlpp::color& c) {
        draw_line_dotted(l.start(), l.end(), spacing, c);
    }

    // --- Circles ---

    void draw_circle(int x1, int y1, int radius) {
        detail::draw_circle(as_render(point{x1, y1}), static_cast <float>(radius));
    }

    void draw_circle(int x1, int y1, int radius, const sdlpp::color& c) {
        detail::draw_circle(as_render(point{x1, y1}), static_cast <float>(radius), c);
    }

    void draw_circle(const circle& c) {
        detail::draw_circle(as_render(point{c.x, c.y}), static_cast <float>(c.radius));
    }

    void draw_circle(const circle& shape, const sdlpp::color& c) {
        detail::draw_circle(as_render(point{shape.x, shape.y}), static_cast <float>(shape.radius), c);
    }

    // --- Filled Circles ---

    void draw_circle_fill(int x1, int y1, int radius) {
        detail::draw_circle_fill(as_render(point{x1, y1}), static_cast <float>(radius));
    }

    void draw_circle_fill(int x1, int y1, int radius, const sdlpp::color& c) {
        detail::draw_circle_fill(as_render(point{x1, y1}), static_cast <float>(radius), c);
    }

    void draw_circle_fill(const circle& c) {
        detail::draw_circle_fill(as_render(point{c.x, c.y}), static_cast <float>(c.radius));
    }

    void draw_circle_fill(const circle& shape, const sdlpp::color& c) {
        detail::draw_circle_fill(as_render(point{shape.x, shape.y}), static_cast <float>(shape.radius), c);
    }

    // --- Arrows ---

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, thickness);
    }

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, const sdlpp::color& c) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, 1.0f, c);
    }

    void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                    const sdlpp::color& c) {
        detail::draw_arrow(as_render(from), as_render(to), static_cast <float>(head_size), head_angle, thickness, c);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, float thickness) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, thickness);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, const sdlpp::color& c) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, c);
    }

    void draw_arrow(const line& l, int head_size, float head_angle, float thickness, const sdlpp::color& c) {
        draw_arrow(l.start(), l.end(), head_size, head_angle, thickness, c);
    }

    // --- Crosses ---

    void draw_cross(const point& center, int size, float thickness) {
        detail::draw_cross(as_render(center), static_cast <float>(size), thickness);
    }

    void draw_cross(const point& center, int size, const sdlpp::color& c) {
        detail::draw_cross(as_render(center), static_cast <float>(size), 1.0f, c);
    }

    void draw_cross(const point& center, int size, float thickness, const sdlpp::color& c) {
        detail::draw_cross(as_render(center), static_cast <float>(size), thickness, c);
    }

    // --- Textures ---

    namespace {
        // Drawing is logically const: the only texture state touched (tint) is restored.
        [[nodiscard]] sdlpp::texture& drawable(const texture& t) noexcept {
            return const_cast <sdlpp::texture&>(t.native());
        }

        // What a tint multiplies a source's pixels by (painter.md §2.13): its colour and alpha for
        // a straight source. A premultiplied source holds colour already multiplied by alpha, so
        // the tint's alpha scales its colour too.
        [[nodiscard]] color tint_modulation(const color& tint, alpha_mode mode) noexcept {
            if (mode != alpha_mode::premultiplied || tint.a == 255) {
                return tint;
            }
            const auto times_alpha = [&](std::uint8_t v) {
                return static_cast <std::uint8_t>((static_cast <unsigned>(v) * tint.a + 127u) / 255u);
            };
            return color{times_alpha(tint.r), times_alpha(tint.g), times_alpha(tint.b), tint.a};
        }

        // The tint as a vertex colour, for the textured-geometry paths.
        [[nodiscard]] sdlpp::fcolor vertex_tint(const color& tint, alpha_mode mode) noexcept {
            const color m = tint_modulation(tint, mode);
            return sdlpp::fcolor{static_cast <float>(m.r) / 255.0f, static_cast <float>(m.g) / 255.0f,
                                 static_cast <float>(m.b) / 255.0f, static_cast <float>(m.a) / 255.0f};
        }

        // Tint is per-texture state in SDL: apply it around one draw and put the neutral value
        // back, so a texture always rests at white / opaque. A white tint touches nothing.
        class tint_scope {
            public:
                tint_scope(const texture& t, const color& tint) noexcept
                    : m_texture(drawable(t)), m_active(tint != color{255, 255, 255, 255}) {
                    if (m_active) {
                        const color mod = tint_modulation(tint, t.alpha_mode());
                        (void) m_texture.set_color_mod(mod);
                        (void) m_texture.set_alpha_mod(mod.a);
                    }
                }

                ~tint_scope() {
                    if (m_active) {
                        (void) m_texture.set_color_mod(color{255, 255, 255, 255});
                        (void) m_texture.set_alpha_mod(255);
                    }
                }

                tint_scope(const tint_scope&) = delete;
                tint_scope& operator=(const tint_scope&) = delete;

            private:
                sdlpp::texture& m_texture;
                bool m_active;
        };
    }

    namespace detail {
        void draw_texture(const texture& t, const render_rect& dst, const texture_draw_params& params) {
            require_scene();
            ENFORCE(!has_diagonal_flip(params.flip), "draw_texture: diagonal flip is not supported; "
                                                     "use draw_texture_quad");
            ENFORCE(std::isfinite(params.rotation_degrees), "texture rotation must be finite");
            if (!target_draws()) {
                return;
            }

            auto& native = drawable(t);
            blend_source(t);
            const tint_scope tint(t, params.tint);
            const std::optional <sdlpp::rect <float>> target{to_sdl(dst, snapping())};
            if (params.rotation_degrees == 0.0f && params.flip == flip_mode::none) {
                DRAW_CHECK(get_renderer().copy(native, params.src, target));
                return;
            }
            const std::optional <sdlpp::point <float>> pivot =
                params.pivot ? std::optional <sdlpp::point <float>>{sdlpp::point <float>{params.pivot->x, params.pivot->y}}
                             : std::nullopt;
            DRAW_CHECK(get_renderer().copy_ex(native, params.src, target, static_cast <double>(params.rotation_degrees),
                                              pivot, to_sdl_flip(params.flip)));
        }
    }

    void draw_texture(const texture& t, const rect& dst, const texture_draw_params& params) {
        detail::draw_texture(t, as_render(dst), params);
    }

    void draw_texture(const texture& t) {
        const dim size = t.size();
        detail::draw_texture(t, render_rect{0.0f, 0.0f, static_cast <float>(size.width),
                                            static_cast <float>(size.height)}, {});
    }

    void draw_texture_quad(const texture& t, const std::array <render_pos, 4>& corners, std::optional <rect> src,
                           const color& tint) {
        if (!target_draws()) {
            return;
        }
        const dim size = t.size();
        const rect s = src.value_or(rect{0, 0, size.width, size.height});
        const float w = static_cast <float>(size.width);
        const float h = static_cast <float>(size.height);
        const float u0 = static_cast <float>(s.x) / w;
        const float v0 = static_cast <float>(s.y) / h;
        const float u1 = static_cast <float>(s.x + s.w) / w;
        const float v1 = static_cast <float>(s.y + s.h) / h;
        const sdlpp::fcolor c = vertex_tint(tint, t.alpha_mode());
        const std::array <sdlpp::uv_pos, 4> uv{{{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}};

        const bool snap = snapping();
        std::array <sdlpp::vertex, 4> vertices{};
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            const render_pos p = snap_pos(corners[i], snap);
            vertices[i] = sdlpp::vertex{.position = sdlpp::render_pos{p.x, p.y}, .color = c, .tex_coord = uv[i]};
        }
        constexpr std::array <int, 6> indices{0, 1, 2, 0, 2, 3};
        blend_source(t);
        DRAW_CHECK(get_renderer().render_geometry(drawable(t), vertices, indices));
    }

    // --- Pictures ---

    namespace {
        // The page texture of @p picture and its rect there. ENFORCE (the registry's): the atlas
        // is registered and the index is in range.
        [[nodiscard]] resolved_visual resolve_picture(atlas_address picture) {
            const auto [page, place] = require_texture_registry().get(picture.atlas, picture.picture_idx);
            return {page, place};
        }

        void check_picture_args(const quad_params& params) {
            ENFORCE(std::isfinite(params.rotation_degrees), "picture rotation must be finite");
            const insets& c = params.crop;
            ENFORCE(c.left >= 0 && c.top >= 0 && c.right >= 0 && c.bottom >= 0,
                    "picture crop insets must not be negative");
        }

        // What is left of @p place (page pixels) once @p crop is taken off; nullopt when nothing is.
        [[nodiscard]] std::optional <rect> cropped(const rect& place, const insets& crop) noexcept {
            const auto w = std::int64_t{place.w} - crop.left - crop.right;
            const auto h = std::int64_t{place.h} - crop.top - crop.bottom;
            if (w <= 0 || h <= 0) {
                return std::nullopt;
            }
            return rect{place.x + crop.left, place.y + crop.top, static_cast <int>(w), static_cast <int>(h)};
        }

        // The corners of what @p crop leaves of a @p w x @p h picture -- top-left, top-right,
        // bottom-right, bottom-left, picture-local -- moved by @p flip.
        [[nodiscard]] std::array <local_point, 4> cropped_corners(float w, float h, const insets& crop,
                                                                  flip_mode flip) noexcept {
            const auto x0 = static_cast <float>(crop.left);
            const auto y0 = static_cast <float>(crop.top);
            const float x1 = w - static_cast <float>(crop.right);
            const float y1 = h - static_cast <float>(crop.bottom);
            return {transform_local_tiled({x0, y0}, w, h, flip), transform_local_tiled({x1, y0}, w, h, flip),
                    transform_local_tiled({x1, y1}, w, h, flip), transform_local_tiled({x0, y1}, w, h, flip)};
        }

        // A picture at a point: the placement rules of the sprite path (draw_visual_impl) with the
        // pivot at the picture's top-left. @p part is what the crop left, on the page; it is drawn
        // where it lies in the whole picture.
        sdlpp::expected <void, std::string> draw_picture_at(const resolved_visual& whole, const rect& part,
                                                            render_pos position, const quad_params& p) {
            auto& renderer = get_renderer();
            const bool snap = snapping();
            position = snap_pos(position, snap);
            const auto w = static_cast <float>(whole.src.w);
            const auto h = static_cast <float>(whole.src.h);

            if (has_diagonal_flip(p.flip)) {
                const auto geometry = build_tiled_geometry(w, h, local_point{}, p.flip, p.scale, snap);
                return draw_sprite_diagonal(renderer, whole.page, part, geometry,
                                            cropped_corners(w, h, p.crop, p.flip), position, p.scale,
                                            p.rotation_degrees, snap,
                                            vertex_tint(p.tint, whole.page.alpha_mode()));
            }

            const bool flip_h = has_flip(p.flip, flip_mode::horizontal);
            const bool flip_v = has_flip(p.flip, flip_mode::vertical);
            const float full_w = scaled_extent(w, p.scale, snap);
            const float full_h = scaled_extent(h, p.scale, snap);
            // The pivot (the top-left) in the whole picture's box, mirrored with the picture.
            const float pivot_x = flip_h ? full_w : 0.0f;
            const float pivot_y = flip_v ? full_h : 0.0f;
            // Where the part lies in that box: the cut edges, mirrored by the flip.
            const float left = scaled_offset(static_cast <float>(p.crop.left), p.scale, snap);
            const float right = scaled_offset(static_cast <float>(p.crop.right), p.scale, snap);
            const float top = scaled_offset(static_cast <float>(p.crop.top), p.scale, snap);
            const float bottom = scaled_offset(static_cast <float>(p.crop.bottom), p.scale, snap);
            const float part_w = full_w - left - right;
            const float part_h = full_h - top - bottom;
            if (part_w <= 0.0f || part_h <= 0.0f) {
                return {}; // scaled down to nothing
            }
            const float off_x = flip_h ? right : left;
            const float off_y = flip_v ? bottom : top;
            const sdlpp::rect <float> dst{position.x - pivot_x + off_x, position.y - pivot_y + off_y, part_w, part_h};

            const bool rotate = p.rotation_degrees != 0.0f;
            const tint_scope tint(whole.page, p.tint);
            return renderer.copy_ex(
                whole.page.native(),
                std::optional <rect>{part},
                std::optional <sdlpp::rect <float>>{dst},
                static_cast <double>(p.rotation_degrees),
                // About the pivot, measured from dst; none at 0 so no rotation is byte-identical.
                rotate ? std::optional <sdlpp::point <float>>{sdlpp::point <float>{pivot_x - off_x, pivot_y - off_y}}
                       : std::optional <sdlpp::point <float>>{},
                to_sdl_flip(p.flip));
        }

        // Where a @p w x @p h picture lies in @p dst, as @p how fits it.
        [[nodiscard]] render_rect fitted(const render_rect& dst, float w, float h, fit how) noexcept {
            switch (how) {
                case fit::stretch:
                    break;
                case fit::aspect:
                    // The bound axis keeps dst's extent exactly; the other is centred.
                    if (dst.w * h <= dst.h * w) {
                        const float fitted_h = h * dst.w / w;
                        return {dst.x, dst.y + (dst.h - fitted_h) / 2.0f, dst.w, fitted_h};
                    } else {
                        const float fitted_w = w * dst.h / h;
                        return {dst.x + (dst.w - fitted_w) / 2.0f, dst.y, fitted_w, dst.h};
                    }
                case fit::centre:
                    return {dst.x + (dst.w - w) / 2.0f, dst.y + (dst.h - h) / 2.0f, w, h};
            }
            return dst;
        }

        // A picture fitted into a rectangle. Flip mirrors it inside its box; rotation turns it
        // about @p dst's centre; @p part (what the crop left, on the page) is drawn where it lies
        // in the whole picture's box.
        sdlpp::expected <void, std::string> draw_picture_in(const resolved_visual& whole, const rect& part,
                                                            const render_rect& dst, fit how, const quad_params& p) {
            auto& renderer = get_renderer();
            const bool snap = snapping();
            const auto w = static_cast <float>(whole.src.w);
            const auto h = static_cast <float>(whole.src.h);
            const float centre_x = dst.x + dst.w / 2.0f;
            const float centre_y = dst.y + dst.h / 2.0f;

            if (has_diagonal_flip(p.flip)) {
                // The axes swap, so the picture is fitted as h x w.
                const render_rect box = fitted(dst, h, w, how);
                const float sx = box.w / h;
                const float sy = box.h / w;
                const auto corners = cropped_corners(w, h, p.crop, p.flip);
                const auto texture_width = static_cast <float>(whole.page.size().width);
                const auto texture_height = static_cast <float>(whole.page.size().height);
                const float u0 = static_cast <float>(part.x) / texture_width;
                const float v0 = static_cast <float>(part.y) / texture_height;
                const float u1 = static_cast <float>(part.x + part.w) / texture_width;
                const float v1 = static_cast <float>(part.y + part.h) / texture_height;
                const std::array <sdlpp::uv_pos, 4> uv{{{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}};
                const sdlpp::fcolor colour = vertex_tint(p.tint, whole.page.alpha_mode());
                const bool rotate = p.rotation_degrees != 0.0f;
                const auto rotor = euler::complex <float>::polar(1.0f, euler::degree <float>(p.rotation_degrees));

                std::array <sdlpp::vertex, 4> vertices{};
                for (std::size_t i = 0; i < vertices.size(); ++i) {
                    render_pos at = snap_pos({box.x + corners[i].x * sx, box.y + corners[i].y * sy}, snap);
                    if (rotate) {
                        const auto turned = euler::complex <float>(at.x - centre_x, at.y - centre_y) * rotor;
                        at = {centre_x + turned.real(), centre_y + turned.imag()};
                    }
                    vertices[i] = sdlpp::vertex{.position = sdlpp::render_pos{at.x, at.y}, .color = colour,
                                                .tex_coord = uv[i]};
                }
                constexpr std::array <int, 6> indices{0, 1, 2, 0, 2, 3};
                return renderer.render_geometry(whole.page.native(), vertices, indices);
            }

            const render_rect box = fitted(dst, w, h, how);
            const float sx = box.w / w;
            const float sy = box.h / h;
            const float left = static_cast <float>(p.crop.left) * sx;
            const float right = static_cast <float>(p.crop.right) * sx;
            const float top = static_cast <float>(p.crop.top) * sy;
            const float bottom = static_cast <float>(p.crop.bottom) * sy;
            const float off_x = has_flip(p.flip, flip_mode::horizontal) ? right : left;
            const float off_y = has_flip(p.flip, flip_mode::vertical) ? bottom : top;
            const sdlpp::rect <float> target = to_sdl(
                render_rect{box.x + off_x, box.y + off_y, box.w - left - right, box.h - top - bottom}, snap);
            if (target.w <= 0.0f || target.h <= 0.0f) {
                return {}; // fitted down to nothing
            }

            const bool rotate = p.rotation_degrees != 0.0f;
            const tint_scope tint(whole.page, p.tint);
            return renderer.copy_ex(
                whole.page.native(),
                std::optional <rect>{part},
                std::optional <sdlpp::rect <float>>{target},
                static_cast <double>(p.rotation_degrees),
                rotate ? std::optional <sdlpp::point <float>>{sdlpp::point <float>{centre_x - target.x,
                                                                                   centre_y - target.y}}
                       : std::optional <sdlpp::point <float>>{},
                to_sdl_flip(p.flip));
        }
    }

    namespace detail {
        void draw_picture(render_pos position, atlas_address picture, const quad_params& params) {
            require_scene();
            ENFORCE(std::isfinite(params.scale) && params.scale > 0.0f,
                    "picture scale must be finite and greater than zero");
            check_picture_args(params);
            if (!picture.atlas.valid()) {
                return; // no picture
            }
            const auto whole = resolve_picture(picture);
            const auto part = cropped(whole.src, params.crop);
            if (!part || !target_draws()) {
                return;
            }
            blend_source(whole.page);
            DRAW_CHECK(draw_picture_at(whole, *part, position, params));
        }

        void draw_picture(const render_rect& dst, atlas_address picture, fit how, const quad_params& params) {
            require_scene();
            ENFORCE(params.scale == 1.0f,
                    "a picture drawn into a rectangle takes no scale: its fit sets the size");
            ENFORCE(how == fit::stretch || how == fit::aspect || how == fit::centre,
                    "unknown fit", static_cast <int>(how));
            check_picture_args(params);
            if (!picture.atlas.valid() || !(dst.w > 0.0f) || !(dst.h > 0.0f)) {
                return; // no picture, or nowhere to draw it
            }
            const auto whole = resolve_picture(picture);
            const auto part = cropped(whole.src, params.crop);
            if (!part || !target_draws()) {
                return;
            }
            blend_source(whole.page);
            DRAW_CHECK(draw_picture_in(whole, *part, dst, how, params));
        }
    }

    void draw_picture(const point& position, atlas_address picture, const quad_params& params) {
        detail::draw_picture(as_render(position), picture, params);
    }

    void draw_picture(const rect& dst, atlas_address picture, fit how, const quad_params& params) {
        detail::draw_picture(as_render(dst), picture, how, params);
    }

    std::uint64_t draw_failure_count() noexcept {
        return g_draw_failures;
    }

    void detail::count_draw_failure() noexcept {
        ++g_draw_failures;
    }
}

#undef DRAW_CHECK
