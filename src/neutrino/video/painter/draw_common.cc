//
// Created by igor on 03/07/2026.
//

#include "video/painter/draw_common.hh"

#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>
#include <euler/complex/complex.hh>
#include <euler/angles/degree.hh>

#include "video/sdl/blend_mode_sdl.hh"
#include "video/sdl/flip_mode_sdl.hh"
#include "video/sdl/line_style_sdl.hh"
#include "video/painter/painter_state_stack.hh"
#include "video/painter/painter_context.hh"
#include "video/texture/target_geometry.hh"

namespace neutrino::detail::drawing {
    const painter_state& painter() {
        return painter_state_stack::instance().state();
    }

    void require_scene() {
        (void) painter_state_stack::instance();
    }

    bool target_draws() {
        require_scene();
        return !target_discards();
    }

    bool gpu_target_draws(const char* call) {
        const bool draws = target_draws();
        ENFORCE(bound_canvas() == nullptr, call, "inside WITH_TARGET(canvas): a canvas takes the painter's "
                "shapes, lines and fills, not textures, pictures, text, sprites, geometry or layers");
        return draws;
    }

    dim target_units() {
        if (const canvas_binding* canvas = bound_canvas()) {
            return canvas->size();
        }
        return bound_target_geometry().units();
    }

    void blend_source(const texture& source) {
        const painter_state& s = painter();
        auto& native = const_cast <sdlpp::texture&>(source.native()); // sdlpp-ok: internal
        DRAW_CHECK(native.set_blend_mode(to_sdl_blend(s.blend, source.alpha_mode())));
    }

    sdlpp::renderer& paint(const sdlpp::color& c, reads_line line) {
        const painter_state& s = painter();
        if (line == reads_line::yes) {
            return paint(c, s.line);
        }
        ENFORCE(bound_canvas() == nullptr, "a draw on the GPU target while a canvas is bound");
        auto& r = get_renderer();
        DRAW_CHECK(r.set_draw_color(c));
        DRAW_CHECK(r.set_draw_blend_mode(to_sdl_blend(s.blend)));
        return r;
    }

    sdlpp::renderer& paint(const sdlpp::color& c, const line_style& line) {
        const painter_state& s = painter();
        ENFORCE(bound_canvas() == nullptr, "a draw on the GPU target while a canvas is bound");
        auto& r = get_renderer();
        DRAW_CHECK(r.set_draw_color(c));
        DRAW_CHECK(r.set_draw_blend_mode(to_sdl_blend(s.blend)));
        DRAW_CHECK(r.set_line_style(to_sdl_line(line)));
        return r;
    }

    sdlpp::surface_renderer& paint(const canvas_binding& canvas, const sdlpp::color& c, reads_line line) {
        return paint(canvas, c, line == reads_line::yes ? painter().line : line_style::solid());
    }

    sdlpp::surface_renderer& paint(const canvas_binding& canvas, const sdlpp::color& c, const line_style& line) {
        const painter_state& s = painter();
        sdlpp::surface_renderer& r = canvas.renderer();
        DRAW_CHECK(r.set_draw_color(c));
        DRAW_CHECK(r.set_draw_blend_mode(to_sdl_blend(s.blend)));
        DRAW_CHECK(r.set_line_style(to_sdl_line(line)));
        DRAW_CHECK(r.set_clip_rect(s.clip));
        canvas.drawn();
        return r;
    }

    sdlpp::rect <double> pixel_area(const sdlpp::rect <float>& r) noexcept {
        double x = static_cast <double>(r.x);
        double y = static_cast <double>(r.y);
        double w = static_cast <double>(r.w);
        double h = static_cast <double>(r.h);
        if (w < 0.0) {
            x += w;
            w = -w;
        }
        if (h < 0.0) {
            y += h;
            h = -h;
        }
        const double x0 = std::ceil(x - 0.5);
        const double y0 = std::ceil(y - 0.5);
        return {x0, y0, std::ceil(x + w - 0.5) - x0, std::ceil(y + h - 0.5) - y0};
    }

    sdlpp::expected <void, std::string> fill_rects(sdlpp::surface_renderer& r,
                                                  const std::vector <sdlpp::rect <float>>& rects) {
        for (const sdlpp::rect <float>& each : rects) {
            if (auto filled = r.fill_rect(pixel_area(each)); !filled) {
                return filled;
            }
        }
        return {};
    }

    bool snapping() noexcept {
        return get_pixel_snap() == pixel_snap::logical;
    }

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

    namespace {
        // A coordinate in the picture's box, scaled: the box's edges land exactly on 0 and
        // @p pixel_extent; a coordinate off the box (a pivot beside the picture) goes on past them.
        [[nodiscard]] float scaled_coordinate(
            float coordinate,
            float extent,
            float pixel_extent,
            float scale,
            bool snap) noexcept {
            if (coordinate < 0.0f) {
                return scaled_offset(coordinate, scale, snap);
            }
            if (coordinate == 0.0f) {
                return 0.0f;
            }
            if (coordinate > extent) {
                return pixel_extent + scaled_offset(coordinate - extent, scale, snap);
            }
            if (coordinate == extent) {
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

    sdlpp::texture& drawable(const texture& t) noexcept {
        return const_cast <sdlpp::texture&>(t.native());
    }

    void require_not_target(const texture& source, const char* call) {
        const sdlpp::texture& native = source.native();
        ENFORCE(!(native && get_renderer().is_target(native)), call, "cannot draw a texture into itself");
    }

    namespace {
        // What a tint multiplies a source's pixels by: its colour and alpha for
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
    }

    sdlpp::fcolor vertex_tint(const color& tint, alpha_mode mode) noexcept {
        const color m = tint_modulation(tint, mode);
        return sdlpp::fcolor{static_cast <float>(m.r) / 255.0f, static_cast <float>(m.g) / 255.0f,
                             static_cast <float>(m.b) / 255.0f, static_cast <float>(m.a) / 255.0f};
    }

    address_mode_scope::address_mode_scope(sdlpp::renderer& renderer, sdlpp::texture_address_mode mode)
        : m_renderer(renderer), m_found(DRAW_CHECK(renderer.get_texture_address_mode())) {
        DRAW_CHECK(renderer.set_texture_address_mode(mode));
    }

    address_mode_scope::~address_mode_scope() {
        DRAW_CHECK(m_renderer.set_texture_address_mode(m_found.first, m_found.second));
    }

    tint_scope::tint_scope(const texture& t, const color& tint) noexcept
        : m_texture(drawable(t)), m_active(tint != color{255, 255, 255, 255}) {
        if (m_active) {
            const color mod = tint_modulation(tint, t.alpha_mode());
            (void) m_texture.set_color_mod(mod);
            (void) m_texture.set_alpha_mod(mod.a);
        }
    }

    tint_scope::~tint_scope() {
        if (m_active) {
            (void) m_texture.set_color_mod(color{255, 255, 255, 255});
            (void) m_texture.set_alpha_mod(255);
        }
    }
}
