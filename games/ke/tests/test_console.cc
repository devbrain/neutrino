//
// RM10's exit test (painter.md RM10): the console over the real game. ` (a global_action) pins
// it; its pauses_below freezes the game while the panel slides down; ` again slides it up and
// unpins it, and the game runs on. Without KE's archive the test is skipped.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/image.hh>
#include <neutrino/video/texture/screenshot.hh>

#include <ke/game/model.hh>
#include <ke/krypton_egg.hh>
#include <ke/scenes/console_scene.hh>

#include "ke_session.hh"

#include <SDL3/SDL.h>

#include <filesystem>
#include <functional>
#include <string>

namespace {
    // Frames until @p done, or false after two seconds: the slide and the game's clock follow
    // real time.
    [[nodiscard]] bool frames_until(ke_test::session& game, const std::function <bool()>& done) {
        const auto deadline = SDL_GetTicks() + 2000;
        while (SDL_GetTicks() < deadline) {
            REQUIRE(game.frame() == SDL_APP_CONTINUE);
            if (done()) {
                return true;
            }
            SDL_Delay(5);
        }
        return false;
    }

    // The panel's bottom edge, a yellow line, all the way down.
    [[nodiscard]] bool panel_down() {
        const neutrino::image shot = neutrino::screenshot();
        const auto px = shot.get_pixel(10, console_scene::panel_height - 1);
        REQUIRE(px.has_value());
        return px->r == 255 && px->g == 235 && px->b == 120;
    }

    [[nodiscard]] unsigned game_clock() {
        return model::instance().get_level_info().animation_ticks;
    }
}

TEST_CASE("` pins the console over KE, which freezes; ` again slides it up and unpins it") {
    const std::string archive = krypton_egg::default_archive;
    if (!std::filesystem::exists(archive)) {
        MESSAGE("no KE archive at ", archive, ": skipped");
        return;
    }
    ke_test::session game;
    REQUIRE(game.init(archive) == SDL_APP_CONTINUE);
    const unsigned start = game_clock();
    REQUIRE(frames_until(game, [&] { return game_clock() > start; })); // the game runs
    CHECK_FALSE(panel_down());

    game.tap(SDL_SCANCODE_GRAVE);
    REQUIRE(frames_until(game, panel_down));
    const unsigned frozen = game_clock();
    for (int i = 0; i < 20; ++i) {
        REQUIRE(game.frame() == SDL_APP_CONTINUE);
        SDL_Delay(5);
    }
    CHECK(game_clock() == frozen); // paused below the console

    game.tap(SDL_SCANCODE_GRAVE);
    CHECK(frames_until(game, [&] { return game_clock() > frozen; })); // unpinned: the game runs on
    CHECK_FALSE(panel_down());
}
