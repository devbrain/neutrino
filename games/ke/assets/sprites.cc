//
// Created by igor on 14/07/2026.
//

#include <ke/assets/sprites.hh>

#include <cmath>
#include <ostream>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>

#include <ke/assets/registry.hh>

namespace rs {
    std::ostream& operator<<(std::ostream& os, bonus b) {
        return os << bonus_name(b);
    }

    ke_sheet make_ke_sheet(const tile_sheet_def& sheet, bool bob_offsets) {
        // One picture per frame rect, in order, so picture i is BOB block i.
        neutrino::image_bank bank = neutrino::slice_image(sheet.image, sheet.source_rects);
        if (bob_offsets) {
            // BOB stores an offset ADDED to an actor's anchor; a pivot is SUBTRACTED from the
            // position drawn at, so the pivot is the offset's negation. A frame with no offset
            // keeps the top-left.
            for (std::size_t i = 0; i < bank.entries.size() && i < sheet.origins.size(); ++i) {
                const neutrino::point o = sheet.origins[i];
                bank.entries[i].pivot = neutrino::anchor::pixel(static_cast <float>(-o.x), static_cast <float>(-o.y));
            }
        }
        const std::size_t count = bank.entries.size();
        ENFORCE(count > 0, "ke: a BOB sheet with no frames");
        neutrino::atlas pictures = neutrino::atlas::create(neutrino::build_atlas(std::move(bank)),
                                                           neutrino::atlas_texture_format::rgba);
        neutrino::sprite frames = neutrino::sprite::create(pictures.address(0), count, ke_tick{1},
                                                           neutrino::sprite_loop::loop);
        return ke_sheet{std::move(pictures), std::move(frames)};
    }

    std::size_t frame_count(const ke_sheet& sheet) {
        return neutrino::get_sprite_properties(sheet.frames).frame_count;
    }

    neutrino::rect frame_rect(const ke_sheet& sheet, std::size_t i) {
        return neutrino::get_sprite_frame_properties(sheet.frames, i).rect;
    }

    neutrino::rect frame_bounds(const ke_sheet& sheet, std::size_t i) {
        const neutrino::sprite_frame_properties f = neutrino::get_sprite_frame_properties(sheet.frames, i);
        return {static_cast <int>(std::lround(-f.pivot.x)), static_cast <int>(std::lround(-f.pivot.y)),
                f.rect.w, f.rect.h};
    }

    neutrino::sprite make_ke_sprite(const ke_sheet& sheet, const ke_anim& anim, neutrino::sprite_loop loop) {
        // The blocks are KE's own, from ke.exe: one the sheet lacks means the archive does not
        // match the game, and address() refuses it, naming the picture.
        neutrino::sprite_builder b;
        for (const std::uint8_t block : anim) {
            b.frame(sheet.pictures.address(block), anim.frame_duration());
        }
        b.loop(loop);
        return std::move(b).build();
    }

    namespace {
        // Upload the named BOB sheet.
        [[nodiscard]] ke_sheet define_sheet(const game_resources& gr, const char* sheet_name, bool bob_offsets = false) {
            const auto it = gr.tile_sheets.find(sheet_name);
            ENFORCE(it != gr.tile_sheets.end(), "ke: no", sheet_name, "sheet in the archive");
            return make_ke_sheet(it->second, bob_offsets);
        }
    } // namespace

    void define_sprites(const game_resources& gr) {
        ke_assets& a = require_ke_assets();

        // These sheets place by top-left so a sprite lines up with the physics coordinate the
        // game draws it at: the paddle/brick collider top-left, or -- via the centred draw in
        // play_game_scene -- the ball collider centre. Keeping the BOB per-frame offset as the
        // pivot would shift each sprite off its body and the walls.
        a.paddle.emplace(define_sheet(gr, "ke_rack"));
        a.bricks.emplace(define_sheet(gr, "ke_brick"));
        a.balls.emplace(define_sheet(gr, "ke_spell"));
        a.board.emplace(define_sheet(gr, "ke_bord"));
        a.fill.emplace(define_sheet(gr, "ke_fill"));
        a.digits.emplace(define_sheet(gr, "ke_digit"));
        // The enemies keep their BOB anchors as the demon changes shape.
        a.enemies.emplace(define_sheet(gr, "ke_nmy", /*bob_offsets=*/true));

        a.hit_wall.emplace(make_ke_sprite(*a.balls, rs::hit_wall_anim, neutrino::sprite_loop::once));
        a.hit_brick.emplace(make_ke_sprite(*a.balls, rs::hit_brick_anim, neutrino::sprite_loop::once));

        a.capsules.clear();
        a.capsules.reserve(rs::ke_spell_capsule_anim.size());
        for (const ke_anim& anim : rs::ke_spell_capsule_anim) {
            a.capsules.push_back(make_ke_sprite(*a.balls, anim, neutrino::sprite_loop::loop));
        }
    }
}
