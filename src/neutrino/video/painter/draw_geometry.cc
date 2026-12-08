//
// Created by igor on 08/12/2026.
//

#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>

#include <cmath>
#include <cstddef>
#include <vector>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace detail::drawing {
        bool repeat_drawn_clamped(dim size, bool renderer_wraps_npot) noexcept {
            const auto power_of_two = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
            return !renderer_wraps_npot && !(power_of_two(size.width) && power_of_two(size.height));
        }
    }

    namespace {
        // ENFORCE: the triangles are well formed, whatever they show.
        void check_triangles(std::span <const vertex> vertices, std::span <const int> indices) {
            if (indices.empty()) {
                ENFORCE(vertices.size() % 3 == 0,
                        "draw_geometry: with no indices, the vertex count must be a multiple of three:",
                        vertices.size());
            } else {
                ENFORCE(indices.size() % 3 == 0, "draw_geometry: the index count must be a multiple of three:",
                        indices.size());
                for (const int i : indices) {
                    ENFORCE(i >= 0 && static_cast <std::size_t>(i) < vertices.size(),
                            "draw_geometry: index", i, "is out of range for", vertices.size(), "vertices");
                }
            }
            for (const vertex& v : vertices) {
                ENFORCE(std::isfinite(v.position.x) && std::isfinite(v.position.y),
                        "draw_geometry: a vertex position is not finite");
                ENFORCE(std::isfinite(v.uv.u) && std::isfinite(v.uv.v), "draw_geometry: a vertex uv is not finite");
            }
        }

        // The vertices SDL is given, rebuilt at each call: a scratch buffer that keeps its
        // capacity. Drawing is main-thread only and calls nothing that draws.
        [[nodiscard]] std::vector <sdlpp::vertex>& scratch(std::size_t n) {
            static std::vector <sdlpp::vertex> buffer;
            buffer.resize(n);
            return buffer;
        }

        // @p vertices as SDL takes them: positions snapped by the policy, colours in the form
        // @p mode needs, uv mapped by @p to_uv.
        template<typename ToUv>
        [[nodiscard]] std::span <const sdlpp::vertex> converted(std::span <const vertex> vertices, alpha_mode mode,
                                                                ToUv to_uv) {
            const bool snap = snapping();
            auto& out = scratch(vertices.size());
            for (std::size_t i = 0; i < vertices.size(); ++i) {
                const vertex& v = vertices[i];
                const render_pos p = snap_pos(v.position, snap);
                out[i] = sdlpp::vertex{.position = sdlpp::render_pos{p.x, p.y},
                                       .color = vertex_tint(v.color, mode),
                                       .tex_coord = to_uv(v.uv)};
            }
            return out;
        }

        [[nodiscard]] sdlpp::expected <void, std::string> submit(const sdlpp::texture* source,
                                                               std::span <const sdlpp::vertex> vertices,
                                                               std::span <const int> indices) {
            auto& renderer = get_renderer();
            if (source == nullptr) {
                return indices.empty() ? renderer.render_geometry(vertices) : renderer.render_geometry(vertices, indices);
            }
            return indices.empty() ? renderer.render_geometry(*source, vertices)
                                   : renderer.render_geometry(*source, vertices, indices);
        }
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices) {
        require_scene();
        check_triangles(vertices, indices);
        if (vertices.empty() || !target_draws()) {
            return;
        }
        const auto sdl_vertices = converted(vertices, alpha_mode::straight, [](uv_pos) { return sdlpp::uv_pos{}; });
        // The draw colour is set too, from the painter state, so nothing is left from an earlier
        // call; the vertices' colours are what is drawn.
        (void) paint(painter().draw_color);
        DRAW_CHECK(submit(nullptr, sdl_vertices, indices));
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices, atlas_address picture) {
        require_scene();
        check_triangles(vertices, indices);
        for (const vertex& v : vertices) {
            ENFORCE(v.uv.u >= 0.0f && v.uv.u <= 1.0f && v.uv.v >= 0.0f && v.uv.v <= 1.0f,
                    "draw_geometry: a picture's uv must be within 0..1, outside it shows its neighbours:", v.uv.u,
                    v.uv.v);
        }
        if (!picture.atlas.valid()) {
            return; // no picture
        }
        const auto [page, place] = require_texture_registry().get(picture.atlas, picture.picture_idx);
        if (vertices.empty() || !target_draws()) {
            return;
        }
        const dim page_size = page.size();
        const float page_w = static_cast <float>(page_size.width);
        const float page_h = static_cast <float>(page_size.height);
        const auto sdl_vertices = converted(vertices, page.alpha_mode(), [&](uv_pos uv) {
            return sdlpp::uv_pos{(static_cast <float>(place.x) + uv.u * static_cast <float>(place.w)) / page_w,
                                 (static_cast <float>(place.y) + uv.v * static_cast <float>(place.h)) / page_h};
        });
        auto& renderer = get_renderer();
        blend_source(page);
        DRAW_CHECK(renderer.set_texture_address_mode(sdlpp::texture_address_mode::clamp));
        DRAW_CHECK(submit(&drawable(page), sdl_vertices, indices));
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices, const texture& source,
                       uv_wrap wrap) {
        require_scene();
        ENFORCE(wrap == uv_wrap::clamp || wrap == uv_wrap::repeat, "unknown uv_wrap", static_cast <int>(wrap));
        check_triangles(vertices, indices);
        auto& renderer = get_renderer();
        const sdlpp::texture& native = drawable(source);
        ENFORCE(!(native && renderer.is_target(native)), "draw_geometry: a texture cannot be drawn into itself");
        if (vertices.empty() || !target_draws()) {
            return;
        }
        const auto sdl_vertices = converted(vertices, source.alpha_mode(), [](uv_pos uv) {
            return sdlpp::uv_pos{uv.u, uv.v};
        });
        blend_source(source);
        if (wrap == uv_wrap::clamp) {
            DRAW_CHECK(renderer.set_texture_address_mode(sdlpp::texture_address_mode::clamp));
            DRAW_CHECK(submit(&native, sdl_vertices, indices));
            return;
        }
        const auto wraps_npot = renderer.can_wrap_npot_textures();
        if (repeat_drawn_clamped(source.size(), wraps_npot.value_or(false))) {
            DRAW_CHECK(sdlpp::expected <void, std::string>{sdlpp::make_unexpectedf(
                "draw_geometry: the renderer cannot repeat a texture side that is not a power of two; "
                "it is clamped there")});
        }
        DRAW_CHECK(renderer.set_texture_address_mode(sdlpp::texture_address_mode::wrap));
        DRAW_CHECK(submit(&native, sdl_vertices, indices));
        // Every other textured geometry draw keeps its uv within 0..1 and leaves the mode alone:
        // put back the clamp they see.
        DRAW_CHECK(renderer.set_texture_address_mode(sdlpp::texture_address_mode::clamp));
    }
}
