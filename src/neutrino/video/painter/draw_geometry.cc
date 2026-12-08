//
// Created by igor on 08/12/2026.
//

#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"

namespace neutrino {
    using namespace detail::drawing;

    namespace detail::drawing {
        bool repeat_drawn_clamped(std::span <const vertex> vertices, dim size, bool renderer_wraps_npot) noexcept {
            if (renderer_wraps_npot) {
                return false;
            }
            const auto power_of_two = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
            const auto outside = [](float c) { return c < 0.0f || c > 1.0f; };
            const bool u_clamped = !power_of_two(size.width);
            const bool v_clamped = !power_of_two(size.height);
            return std::ranges::any_of(vertices, [&](const vertex& v) {
                return (u_clamped && outside(v.uv.u)) || (v_clamped && outside(v.uv.v));
            });
        }
    }

    namespace {
        // The triangles of a call: the vertices in threes, or every three indices.
        struct triangles {
            std::span <const vertex> vertices;
            std::optional <std::span <const int>> indices; // none: the vertices in threes

            // Nothing to draw: no vertices, or indices given and none of them.
            [[nodiscard]] bool none() const noexcept {
                return indices ? indices->empty() : vertices.empty();
            }
        };

        // ENFORCE: the triangles are well formed, whatever they show.
        void check_triangles(const triangles& t) {
            if (!t.indices) {
                ENFORCE(t.vertices.size() % 3 == 0,
                        "draw_geometry: without indices, the vertex count must be a multiple of three:",
                        t.vertices.size());
            } else {
                ENFORCE(t.indices->size() % 3 == 0, "draw_geometry: the index count must be a multiple of three:",
                        t.indices->size());
                for (const int i : *t.indices) {
                    ENFORCE(i >= 0 && static_cast <std::size_t>(i) < t.vertices.size(),
                            "draw_geometry: index", i, "is out of range for", t.vertices.size(), "vertices");
                }
            }
            for (const vertex& v : t.vertices) {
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

        // The renderer's texture address mode is shared state, read by every geometry draw;
        // SDL's default, automatic, repeats where a uv leaves 0..1. Set for one draw, and the
        // mode found is put back.
        class address_mode_scope {
            public:
                address_mode_scope(sdlpp::renderer& renderer, sdlpp::texture_address_mode mode)
                    : m_renderer(renderer), m_found(DRAW_CHECK(renderer.get_texture_address_mode())) {
                    DRAW_CHECK(renderer.set_texture_address_mode(mode));
                }

                ~address_mode_scope() {
                    DRAW_CHECK(m_renderer.set_texture_address_mode(m_found.first, m_found.second));
                }

                address_mode_scope(const address_mode_scope&) = delete;
                address_mode_scope& operator=(const address_mode_scope&) = delete;

            private:
                sdlpp::renderer& m_renderer;
                std::pair <sdlpp::texture_address_mode, sdlpp::texture_address_mode> m_found;
        };

        [[nodiscard]] sdlpp::expected <void, std::string> submit(const sdlpp::texture* source,
                                                               std::span <const sdlpp::vertex> vertices,
                                                               std::optional <std::span <const int>> indices) {
            auto& renderer = get_renderer();
            if (source == nullptr) {
                return indices ? renderer.render_geometry(vertices, *indices) : renderer.render_geometry(vertices);
            }
            return indices ? renderer.render_geometry(*source, vertices, *indices)
                           : renderer.render_geometry(*source, vertices);
        }

        void draw_untextured(const triangles& t) {
            require_scene();
            check_triangles(t);
            if (t.none() || !target_draws()) {
                return;
            }
            const auto sdl_vertices = converted(t.vertices, alpha_mode::straight,
                                                [](uv_pos) { return sdlpp::uv_pos{}; });
            // The draw colour is set too, from the painter state, so nothing is left from an earlier
            // call; the vertices' colours are what is drawn.
            (void) paint(painter().draw_color);
            DRAW_CHECK(submit(nullptr, sdl_vertices, t.indices));
        }

        void draw_picture_geometry(const triangles& t, atlas_address picture) {
            require_scene();
            check_triangles(t);
            for (const vertex& v : t.vertices) {
                ENFORCE(v.uv.u >= 0.0f && v.uv.u <= 1.0f && v.uv.v >= 0.0f && v.uv.v <= 1.0f,
                        "draw_geometry: a picture's uv must be within 0..1, outside it shows its neighbours:", v.uv.u,
                        v.uv.v);
            }
            if (!picture.atlas.valid()) {
                return; // no picture
            }
            const auto [page, place] = require_texture_registry().get(picture.atlas, picture.picture_idx);
            if (t.none() || !target_draws()) {
                return;
            }
            const dim page_size = page.size();
            const float page_w = static_cast <float>(page_size.width);
            const float page_h = static_cast <float>(page_size.height);
            const auto sdl_vertices = converted(t.vertices, page.alpha_mode(), [&](uv_pos uv) {
                return sdlpp::uv_pos{(static_cast <float>(place.x) + uv.u * static_cast <float>(place.w)) / page_w,
                                     (static_cast <float>(place.y) + uv.v * static_cast <float>(place.h)) / page_h};
            });
            blend_source(page);
            const address_mode_scope address(get_renderer(), sdlpp::texture_address_mode::clamp);
            DRAW_CHECK(submit(&drawable(page), sdl_vertices, t.indices));
        }

        void draw_texture_geometry(const triangles& t, const texture& source, uv_wrap wrap) {
            require_scene();
            ENFORCE(wrap == uv_wrap::clamp || wrap == uv_wrap::repeat, "unknown uv_wrap", static_cast <int>(wrap));
            check_triangles(t);
            require_not_target(source, "draw_geometry");
            if (t.none() || !target_draws()) {
                return;
            }
            const auto sdl_vertices = converted(t.vertices, source.alpha_mode(), [](uv_pos uv) {
                return sdlpp::uv_pos{uv.u, uv.v};
            });
            auto& renderer = get_renderer();
            if (wrap == uv_wrap::repeat
                && repeat_drawn_clamped(t.vertices, source.size(), renderer.can_wrap_npot_textures().value_or(false))) {
                DRAW_CHECK(sdlpp::expected <void, std::string>{sdlpp::make_unexpectedf(
                    "draw_geometry: the renderer cannot repeat a texture side that is not a power of two; "
                    "it is clamped there")});
            }
            blend_source(source);
            const address_mode_scope address(renderer, wrap == uv_wrap::repeat ? sdlpp::texture_address_mode::wrap
                                                                                : sdlpp::texture_address_mode::clamp);
            DRAW_CHECK(submit(&drawable(source), sdl_vertices, t.indices));
        }
    }

    void draw_geometry(std::span <const vertex> vertices) {
        draw_untextured({vertices, std::nullopt});
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices) {
        draw_untextured({vertices, indices});
    }

    void draw_geometry(std::span <const vertex> vertices, atlas_address picture) {
        draw_picture_geometry({vertices, std::nullopt}, picture);
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices, atlas_address picture) {
        draw_picture_geometry({vertices, indices}, picture);
    }

    void draw_geometry(std::span <const vertex> vertices, const texture& source, uv_wrap wrap) {
        draw_texture_geometry({vertices, std::nullopt}, source, wrap);
    }

    void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices, const texture& source,
                       uv_wrap wrap) {
        draw_texture_geometry({vertices, indices}, source, wrap);
    }
}
