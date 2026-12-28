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
#include "video/painter/camera_projection.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"
#include "video/painter/draw_picture_exact.hh"
#include "video/sdl/flip_mode_sdl.hh"

namespace neutrino {
    using namespace detail::drawing;
    using detail::has_diagonal_flip;
    using detail::has_flip;
    using detail::to_sdl_flip;

    namespace {
        // A picture as drawn: its page texture, its rect there and its own pivot (picture pixels).
        struct resolved_picture {
            resolved_visual whole;
            local_point pivot;
        };

        // ENFORCE (the registry's): the atlas is registered and the index is in range. nullopt
        // for an empty picture, which draws nothing.
        [[nodiscard]] std::optional <resolved_picture> resolve_picture(atlas_address picture) {
            const auto found = require_texture_registry().picture(picture.atlas, picture.picture_idx);
            if (!found.page) {
                return std::nullopt;
            }
            const fpoint own = found.where.pivot_point();
            return resolved_picture{{*found.page, found.where.place}, {own.x, own.y}};
        }

        void check_picture_args(const quad_params& params) {
            ENFORCE(std::isfinite(params.scale) && params.scale > 0.0f,
                    "picture scale must be finite and greater than zero");
            ENFORCE(std::isfinite(params.rotation_degrees), "picture rotation must be finite");
            if (params.pivot) {
                ENFORCE(std::isfinite(params.pivot->x()) && std::isfinite(params.pivot->y()),
                        "picture pivot must be finite");
            }
            const insets& c = params.crop;
            ENFORCE(c.left >= 0 && c.top >= 0 && c.right >= 0 && c.bottom >= 0,
                    "picture crop insets must not be negative");
        }

        // Where the draw holds @p picture, in its own pixels: @p pivot, or unset, the picture's own.
        [[nodiscard]] local_point pivot_in(const std::optional <anchor>& pivot, const resolved_picture& picture) noexcept {
            if (!pivot) {
                return picture.pivot;
            }
            if (pivot->units() == anchor::unit::fraction) {
                return {pivot->x() * static_cast <float>(picture.whole.src.w),
                        pivot->y() * static_cast <float>(picture.whole.src.h)};
            }
            return {pivot->x(), pivot->y()};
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

        // A picture at a point: the placement rules of the old sprite path (draw_visual_impl in
        // world/draw_sheet_sprite.cc), its pivot in place of the visual's origin. @p part is what
        // the crop left, on the page; it is drawn where it lies in the whole picture.
        sdlpp::expected <void, std::string> draw_picture_at(const resolved_picture& picture, const rect& part,
                                                            render_pos position, const quad_params& p) {
            const resolved_visual& whole = picture.whole;
            auto& renderer = get_renderer();
            const bool snap = snapping();
            position = snap_pos(position, snap);
            const auto w = static_cast <float>(whole.src.w);
            const auto h = static_cast <float>(whole.src.h);
            const local_point pivot = pivot_in(p.pivot, picture);

            if (has_diagonal_flip(p.flip)) {
                const auto geometry = build_tiled_geometry(w, h, pivot, p.flip, p.scale, snap);
                return draw_sprite_diagonal(renderer, whole.page, part, geometry,
                                            cropped_corners(w, h, p.crop, p.flip), position, p.scale,
                                            p.rotation_degrees, snap,
                                            vertex_tint(p.tint, whole.page.alpha_mode()));
            }

            const bool flip_h = has_flip(p.flip, flip_mode::horizontal);
            const bool flip_v = has_flip(p.flip, flip_mode::vertical);
            const float full_w = scaled_extent(w, p.scale, snap);
            const float full_h = scaled_extent(h, p.scale, snap);
            // The pivot in the whole picture's box, scaled, and carried by the flip.
            float pivot_x = scaled_offset(pivot.x, p.scale, snap);
            float pivot_y = scaled_offset(pivot.y, p.scale, snap);
            if (flip_h) {
                pivot_x = full_w - pivot_x;
            }
            if (flip_v) {
                pivot_y = full_h - pivot_y;
            }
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
        [[nodiscard]] render_rect fitted(const render_rect& dst, float w, float h, fit_mode how) noexcept {
            switch (how) {
                case fit_mode::stretch:
                    break;
                case fit_mode::aspect:
                    // The bound axis keeps dst's extent exactly; the other is centred.
                    if (dst.w * h <= dst.h * w) {
                        const float fitted_h = h * dst.w / w;
                        return {dst.x, dst.y + (dst.h - fitted_h) / 2.0f, dst.w, fitted_h};
                    } else {
                        const float fitted_w = w * dst.h / h;
                        return {dst.x + (dst.w - fitted_w) / 2.0f, dst.y, fitted_w, dst.h};
                    }
                case fit_mode::centre:
                    return {dst.x + (dst.w - w) / 2.0f, dst.y + (dst.h - h) / 2.0f, w, h};
            }
            return dst;
        }

        // @p v moved away from @p pivot by @p scale. At 1 it is @p v exactly, so an unscaled
        // picture lands where its fit puts it to the bit (the seam-free tile path).
        [[nodiscard]] float about(float v, float pivot, float scale) noexcept {
            return scale == 1.0f ? v : pivot + (v - pivot) * scale;
        }

        // A picture fitted into a rectangle, then scaled and turned about its pivot. Flip mirrors
        // it inside its box, carrying the pivot with it; @p part (what the crop left, on the page)
        // is drawn where it lies in the whole picture's box.
        sdlpp::expected <void, std::string> draw_picture_in(const resolved_picture& picture, const rect& part,
                                                            const render_rect& dst, fit_mode how, const quad_params& p) {
            const resolved_visual& whole = picture.whole;
            auto& renderer = get_renderer();
            const bool snap = snapping();
            const auto w = static_cast <float>(whole.src.w);
            const auto h = static_cast <float>(whole.src.h);
            // The pivot as a point of the flipped picture: in its box, the flip carries it along.
            const local_point carried = transform_local_tiled(pivot_in(p.pivot, picture), w, h, p.flip);
            const bool rotate = p.rotation_degrees != 0.0f;

            if (has_diagonal_flip(p.flip)) {
                // The axes swap, so the picture is fitted as h x w.
                const render_rect box = fitted(dst, h, w, how);
                const float sx = box.w / h;
                const float sy = box.h / w;
                const float pivot_x = box.x + carried.x * sx;
                const float pivot_y = box.y + carried.y * sy;
                const auto corners = cropped_corners(w, h, p.crop, p.flip);
                const auto texture_width = static_cast <float>(whole.page.size().width);
                const auto texture_height = static_cast <float>(whole.page.size().height);
                const float u0 = static_cast <float>(part.x) / texture_width;
                const float v0 = static_cast <float>(part.y) / texture_height;
                const float u1 = static_cast <float>(part.x + part.w) / texture_width;
                const float v1 = static_cast <float>(part.y + part.h) / texture_height;
                const std::array <sdlpp::uv_pos, 4> uv{{{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}};
                const sdlpp::fcolor colour = vertex_tint(p.tint, whole.page.alpha_mode());
                const auto rotor = euler::complex <float>::polar(1.0f, euler::degree <float>(p.rotation_degrees));

                std::array <sdlpp::vertex, 4> vertices{};
                for (std::size_t i = 0; i < vertices.size(); ++i) {
                    render_pos at = snap_pos({about(box.x + corners[i].x * sx, pivot_x, p.scale),
                                              about(box.y + corners[i].y * sy, pivot_y, p.scale)},
                                             snap);
                    if (rotate) {
                        const auto turned = euler::complex <float>(at.x - pivot_x, at.y - pivot_y) * rotor;
                        at = {pivot_x + turned.real(), pivot_y + turned.imag()};
                    }
                    vertices[i] = sdlpp::vertex{.position = sdlpp::render_pos{at.x, at.y}, .color = colour,
                                                .tex_coord = uv[i]};
                }
                constexpr std::array <int, 6> indices{0, 1, 2, 0, 2, 3};
                return renderer.render_geometry(whole.page.native(), vertices, indices);
            }

            const render_rect fit_box = fitted(dst, w, h, how);
            const float pivot_x = fit_box.x + carried.x * fit_box.w / w;
            const float pivot_y = fit_box.y + carried.y * fit_box.h / h;
            const render_rect box{about(fit_box.x, pivot_x, p.scale), about(fit_box.y, pivot_y, p.scale),
                                  fit_box.w * p.scale, fit_box.h * p.scale};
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

            const tint_scope tint(whole.page, p.tint);
            return renderer.copy_ex(
                whole.page.native(),
                std::optional <rect>{part},
                std::optional <sdlpp::rect <float>>{target},
                static_cast <double>(p.rotation_degrees),
                rotate ? std::optional <sdlpp::point <float>>{sdlpp::point <float>{pivot_x - target.x,
                                                                                   pivot_y - target.y}}
                       : std::optional <sdlpp::point <float>>{},
                to_sdl_flip(p.flip));
        }
    }

    namespace detail {
        void draw_picture_exact(const render_rect& dst, atlas_address picture, const color& tint, const char* call) {
            require_scene();
            const bool draws = gpu_target_draws(call);
            if (!picture.atlas.valid()) {
                return; // no picture
            }
            const auto resolved = resolve_picture(picture);
            if (!resolved || !draws) {
                return; // an empty picture, or a target that discards drawing
            }
            const resolved_visual& whole = resolved->whole;
            blend_source(whole.page);
            const tint_scope tinted(whole.page, tint);
            DRAW_CHECK(get_renderer().copy(whole.page.native(), std::optional <rect>{whole.src},
                                           std::optional <sdlpp::rect <float>>{to_sdl(dst, false)}));
        }

        void draw_picture(render_pos position, atlas_address picture, const quad_params& params) {
            require_scene();
            check_picture_args(params);
            const bool draws = gpu_target_draws("draw_picture");
            if (!picture.atlas.valid()) {
                return; // no picture
            }
            const auto resolved = resolve_picture(picture);
            if (!resolved) {
                return; // an empty picture
            }
            const auto part = cropped(resolved->whole.src, params.crop);
            if (!part || !draws) {
                return;
            }
            blend_source(resolved->whole.page);
            DRAW_CHECK(draw_picture_at(*resolved, *part, position, params));
        }

        void draw_picture(world_pos position, atlas_address picture, const quad_params& params) {
            // The arguments as given, before the zoom scales them: a wrong one is named as passed.
            require_scene();
            check_picture_args(params);
            const camera_projection at = through_camera(position);
            quad_params zoomed = params;
            zoomed.scale *= at.zoom;
            ENFORCE(std::isfinite(zoomed.scale) && zoomed.scale > 0.0f,
                    "picture scale times the camera's zoom must be finite and greater than zero:", params.scale,
                    at.zoom);
            draw_picture(at.position, picture, zoomed);
        }

        void draw_picture(const render_rect& dst, atlas_address picture, fit_mode how, const quad_params& params) {
            require_scene();
            ENFORCE(how == fit_mode::stretch || how == fit_mode::aspect || how == fit_mode::centre,
                    "unknown fit_mode", static_cast <int>(how));
            check_picture_args(params);
            const bool draws = gpu_target_draws("draw_picture");
            if (!picture.atlas.valid() || !(dst.w > 0.0f) || !(dst.h > 0.0f)) {
                return; // no picture, or nowhere to draw it
            }
            const auto resolved = resolve_picture(picture);
            if (!resolved) {
                return; // an empty picture
            }
            const auto part = cropped(resolved->whole.src, params.crop);
            if (!part || !draws) {
                return;
            }
            blend_source(resolved->whole.page);
            DRAW_CHECK(draw_picture_in(*resolved, *part, dst, how, params));
        }
    }

    void draw_picture(const point& position, atlas_address picture, const quad_params& params) {
        detail::draw_picture(as_render(position), picture, params);
    }

    void draw_picture(const rect& dst, atlas_address picture, fit_mode how, const quad_params& params) {
        detail::draw_picture(as_render(dst), picture, how, params);
    }
}
