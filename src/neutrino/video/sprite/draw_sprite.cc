//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/sprite/draw_sprite.hh>

#include "services/service_access.hh"
#include "video/sprite/sprite_registry.hh"

namespace neutrino {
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
