//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/device.hh>
#include <failsafe/enforce.hh>

#include <cmath>
#include <optional>

#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/draw_common.hh"
#include "video/sdl/flip_mode_sdl.hh"
#include "video/sprite/sprites_manager.hh"
#include "video/sprite/sprite_registry.hh"

namespace neutrino {
    using namespace detail::drawing;
    using detail::has_diagonal_flip;
    using detail::has_flip;
    using detail::to_sdl_flip;

    namespace {
        [[nodiscard]] resolved_visual resolve_visual(const texture_registry& registry,
                                                     const sprite_sheet& sheet,
                                                     const sprite_visual& visual) {
            const auto [page, picture] = registry.get(sheet.atlas(), visual.picture);
            const auto& r = visual.texture_rect;
            return {page, rect{picture.x + r.x, picture.y + r.y, r.w, r.h}};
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
    }

    namespace detail {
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

    // ---- sprites (sprite.hh): a frame's image, drawn as draw_picture draws it ------------------

    namespace {
        [[nodiscard]] atlas_address frame_image(sprite_id sprite, std::size_t frame) {
            return require_sprite_registry().get(sprite).frame(frame).image;
        }
    }

    void draw_sprite(const point& position, sprite_id sprite, std::size_t frame, const quad_params& params) {
        draw_picture(position, frame_image(sprite, frame), params);
    }

    void detail::draw_sprite(render_pos position, sprite_id sprite, std::size_t frame, const quad_params& params) {
        detail::draw_picture(position, frame_image(sprite, frame), params);
    }

    void detail::draw_sprite(world_pos position, sprite_id sprite, std::size_t frame, const quad_params& params) {
        detail::draw_picture(position, frame_image(sprite, frame), params);
    }

    void draw_sprite(const point& position, const sprite_instance& instance, const quad_params& params) {
        draw_picture(position, frame_image(instance.sprite(), instance.frame()), params);
    }

    void detail::draw_sprite(render_pos position, const sprite_instance& instance, const quad_params& params) {
        detail::draw_picture(position, frame_image(instance.sprite(), instance.frame()), params);
    }

    void detail::draw_sprite(world_pos position, const sprite_instance& instance, const quad_params& params) {
        detail::draw_picture(position, frame_image(instance.sprite(), instance.frame()), params);
    }
}
