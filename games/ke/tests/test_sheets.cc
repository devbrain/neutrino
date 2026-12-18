//
// KE's sheets (assets/sprites.hh): each BOB sheet uploaded as pictures in block order, held by
// the top-left, or -- the enemies -- by the BOB offset, which the game adds to an actor's
// position; and the sparks and capsules as sprites of those pictures, at KE's 70 Hz. The real
// game runs on KE's resource archive (ke_session.hh); without the archive the test is skipped.
//
#include <doctest/doctest.h>

#include <neutrino/video/sprite.hh>

#include <ke/assets/registry.hh>
#include <ke/assets/sprites.hh>
#include <ke/game/mechanics.hh>
#include <ke/game/model.hh>
#include <ke/krypton_egg.hh>

#include "ke_session.hh"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>

namespace {
    // Every frame of @p sheet has its BOB rect's size; @p offsets: it is held by its BOB offset,
    // else by its top-left.
    void check_sheet(const rs::ke_sheet& sheet, const rs::tile_sheet_def& bob, bool offsets) {
        REQUIRE(rs::frame_count(sheet) == bob.source_rects.size());
        for (std::size_t i = 0; i < bob.source_rects.size(); ++i) {
            CAPTURE(i);
            const neutrino::rect src = bob.source_rects[i];
            CHECK(rs::frame_rect(sheet, i) == neutrino::rect{0, 0, src.w, src.h});
            const neutrino::point at = offsets && i < bob.origins.size() ? bob.origins[i] : neutrino::point{0, 0};
            CHECK(rs::frame_bounds(sheet, i) == neutrino::rect{at.x, at.y, src.w, src.h});
        }
        CHECK_THROWS((void) rs::frame_rect(sheet, bob.source_rects.size()));
    }

    // @p sprite plays @p anim's blocks of the KE_SPELL pictures, each anim.ticks KE ticks.
    void check_anim(const neutrino::sprite& sprite, const rs::ke_sheet& spell, const rs::ke_anim& anim,
                    neutrino::sprite_loop loop) {
        const neutrino::sprite_properties p = neutrino::get_sprite_properties(sprite);
        REQUIRE(p.frame_count == anim.count);
        CHECK(p.loop == loop);
        for (std::size_t i = 0; i < anim.count; ++i) {
            CAPTURE(i);
            const neutrino::sprite_frame_properties f = neutrino::get_sprite_frame_properties(sprite, i);
            CHECK(f.image.atlas == spell.pictures.address(0).atlas);
            CHECK(f.image.picture_idx == anim.frames[i]);
            CHECK(f.duration.count() == doctest::Approx(anim.ticks / 70.0));
        }
    }
}

TEST_CASE("KE's sheets hold the BOB frames, and its sparks and capsules play them") {
    const std::string archive = krypton_egg::default_archive;
    if (!std::filesystem::exists(archive)) {
        MESSAGE("no KE archive at ", archive, ": skipped");
        return;
    }
    ke_test::session game;
    REQUIRE(game.init(archive) == SDL_APP_CONTINUE);
    REQUIRE(SDL_AppIterate(game.state) == SDL_APP_CONTINUE);

    const rs::ke_assets& a = rs::require_ke_assets();
    REQUIRE(a.m_resources != nullptr);
    const auto& bob = a.m_resources->tile_sheets;

    SUBCASE("the sheets") {
        check_sheet(*a.paddle, bob.at("ke_rack"), false);
        check_sheet(*a.bricks, bob.at("ke_brick"), false);
        check_sheet(*a.balls, bob.at("ke_spell"), false);
        check_sheet(*a.board, bob.at("ke_bord"), false);
        check_sheet(*a.fill, bob.at("ke_fill"), false);
        check_sheet(*a.digits, bob.at("ke_digit"), false);
        check_sheet(*a.enemies, bob.at("ke_nmy"), true);
    }
    SUBCASE("the sparks and the capsules") {
        check_anim(*a.hit_wall, *a.balls, rs::hit_wall_anim, neutrino::sprite_loop::once);
        check_anim(*a.hit_brick, *a.balls, rs::hit_brick_anim, neutrino::sprite_loop::once);
        REQUIRE(a.capsules.size() == rs::ke_spell_capsule_anim.size());
        for (std::size_t i = 0; i < a.capsules.size(); ++i) {
            CAPTURE(i);
            check_anim(a.capsules[i], *a.balls, rs::ke_spell_capsule_anim[i], neutrino::sprite_loop::loop);
        }
    }
}

TEST_CASE("a spark goes on the tick it has played") {
    const std::string archive = krypton_egg::default_archive;
    if (!std::filesystem::exists(archive)) {
        MESSAGE("no KE archive at ", archive, ": skipped");
        return;
    }
    ke_test::session game;
    REQUIRE(game.init(archive) == SDL_APP_CONTINUE);
    REQUIRE(SDL_AppIterate(game.state) == SDL_APP_CONTINUE);

    // The game's own mechanics, ticked here at a fixed step rather than by the frames.
    model& m = model::instance();
    game_mechanics mechanics;
    mechanics.load(m);

    // A spark off the screen, where no ball makes one: the wall's, six frames of six ticks,
    // 36/70 s -- past 61 ticks of 1/120 s, not past 62.
    const neutrino::world_pos where{-100.0f, -100.0f};
    auto& effects = m.get_level_info().effects;
    effects.push_back({where, neutrino::sprite_instance{*rs::require_ke_assets().hit_wall}});
    const auto there = [&effects, where] {
        return std::any_of(effects.begin(), effects.end(), [where](const hit_effect& fx) {
            return fx.pos.x == where.x && fx.pos.y == where.y;
        });
    };
    const neutrino::sim_duration tick{1.0f / 120.0f};
    for (int i = 0; i < 61; ++i) {
        mechanics.tick(m, tick);
    }
    CHECK(there());
    mechanics.tick(m, tick);
    CHECK_FALSE(there());
}
