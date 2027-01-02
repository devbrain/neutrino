//
// What the recipes of How-to > Screens and transitions draw under their screens: the screen's
// size, the stage (a sky, the ground, four crates and a ball), and the game that the pause
// screen, the busy spinner and the save menu lie over, a ball bouncing across the stage.
//

#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <cmath>
#include <string>

namespace stage {
    // The screen every recipe runs on, in render units.
    constexpr int screen_w = 640;
    constexpr int screen_h = 360;
    constexpr neutrino::rect screen{0, 0, screen_w, screen_h};

    // A sky, the ground, four crates standing on it, and a yellow ball centred at (x, y).
    inline void draw_stage(float x, float y) {
        neutrino::draw_rect_fill(screen, neutrino::color{70, 110, 160});
        neutrino::draw_rect_fill(neutrino::rect{0, 280, screen_w, screen_h - 280}, neutrino::color{60, 120, 60});
        for (int i = 0; i < 4; ++i) {
            const neutrino::rect crate{40 + 150 * i, 232, 48, 48};
            neutrino::draw_rect_fill(crate, neutrino::color{150, 100, 50});
            neutrino::draw_rect(crate, neutrino::color{90, 60, 30});
        }
        neutrino::draw_circle_fill(neutrino::render_pos{x, y}, 20.0f, neutrino::color{255, 215, 0});
    }

    // Where the game's ball is after `seconds`: it bounces on the ground as it rolls to the
    // right, and comes round again from the left.
    [[nodiscard]] inline neutrino::render_pos ball_at(float seconds) {
        constexpr float bounce = 1.4f;                                   // seconds from one bounce to the next
        const float t = std::fmod(seconds, bounce) / bounce;            // 0..1 through a bounce
        const float height = 4.0f * t * (1.0f - t);                      // 0 on the ground, 1 at the top
        return {40.0f + std::fmod(60.0f * seconds, 560.0f), 260.0f - 160.0f * height};
    }

    // The game: the stage with the ball where it is after `seconds`, and the whole seconds at
    // the top left.
    inline void draw_game(float seconds, neutrino::font_id font) {
        const neutrino::render_pos ball = ball_at(seconds);
        draw_stage(ball.x, ball.y);
        neutrino::draw_text(neutrino::point{16, 16}, "TIME " + std::to_string(static_cast <int>(seconds)), font,
                            {.color = neutrino::colors::light_gray});
    }
}
