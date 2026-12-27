//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>

#include <cmath>

#include "video/painter/draw_common.hh"
#include "video/sdl/flip_mode_sdl.hh"

namespace neutrino {
    using namespace detail::drawing;
    using detail::has_diagonal_flip;
    using detail::has_flip;
    using detail::to_sdl_flip;

    namespace detail {
        void draw_texture(const texture& t, const render_rect& dst, const texture_draw_params& params) {
            require_scene();
            ENFORCE(!has_diagonal_flip(params.flip), "draw_texture: diagonal flip is not supported; "
                                                     "use draw_texture_quad");
            ENFORCE(std::isfinite(params.rotation_degrees), "texture rotation must be finite");
            require_not_target(t, "draw_texture");
            if (!gpu_target_draws("draw_texture")) {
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
        require_scene();
        require_not_target(t, "draw_texture_quad");
        if (!gpu_target_draws("draw_texture_quad")) {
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
}
