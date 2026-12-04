//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>
#include <euler/complex/complex.hh>
#include <euler/angles/degree.hh>

#include <cmath>
#include <cstdint>
#include <optional>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"
#include "video/sdl/flip_mode_sdl.hh"

namespace neutrino {
    using namespace detail::drawing;
    using detail::has_diagonal_flip;
    using detail::has_flip;
    using detail::to_sdl_flip;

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
}
