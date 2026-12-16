//
// Created by igor on 06/12/2026.
//

/**
 * @file night_lake.hh
 * @brief The pictures the layer tutorials (06 to 12, and 16) draw into their layers: a night
 *        sky over a lake, mountains, hills with pines, a boat, buoys, fireflies, and a key bar;
 *        and the font their text is drawn in.
 *
 * Plain drawing with the painter's primitives, nothing about layers: it lives here so that
 * each tutorial shows only what it teaches. Every picture is drawn in render units of a
 * 640×360 screen, except the boat and the buoys, which are drawn in the pixels of a 320×180
 * world layer.
 */

#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string_view>

namespace night_lake {
    using neutrino::color;
    using neutrino::point;
    using neutrino::rect;

    // The screen in render units: the logical size the window scales up.
    inline constexpr int screen_w = 640;
    inline constexpr int screen_h = 360;
    inline constexpr rect screen{0, 0, screen_w, screen_h};
    inline constexpr int horizon = 250;              // where the hills meet the lake

    // The world layer: half the screen's resolution, so one world pixel is 2×2 render units.
    inline constexpr int world_w = screen_w / 2;
    inline constexpr int world_h = screen_h / 2;
    inline constexpr int waterline = horizon / 2 + 6; // where the boat floats, in world pixels

    inline constexpr float tau = 6.28318531f;

    inline constexpr color sky_top{8, 10, 32, 255};
    inline constexpr color sky_low{86, 52, 104, 255};
    inline constexpr color lake_top{34, 30, 78, 255};
    inline constexpr color lake_low{6, 8, 24, 255};
    inline constexpr color moon{236, 232, 208, 255};
    inline constexpr color mountain{52, 40, 84, 255};
    inline constexpr color mountain_rim{96, 78, 134, 255};
    inline constexpr color hill{24, 20, 46, 255};
    inline constexpr color pine{13, 11, 28, 255};
    inline constexpr color water_tint{170, 200, 255, 255}; // a reflection's colour
    inline constexpr color hit_red{255, 70, 70, 255};
    inline constexpr color text_on{255, 214, 92, 255};
    inline constexpr color text_off{120, 120, 150, 255};
    inline constexpr color text_key{220, 220, 235, 255};

    /// 0 → 1 with a gentle start and end.
    [[nodiscard]] inline float smooth(float t) noexcept {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    // ---- text ----------------------------------------------------------------------------

    /// The 8×8 BIOS font, registered while this lives: a scene holds one and draws its text
    /// in it. Nearest-filtered, so text drawn at a scale (text_params::scale) stays crisp. It
    /// converts to the font_id that draw_text() takes.
    class bios_text {
        public:
            bios_text()
                : m_font(neutrino::register_font(neutrino::bios_font::cga_8x8,
                                                 neutrino::atlas_texture_format::automatic,
                                                 neutrino::texture_filter::nearest)) {
            }

            ~bios_text() {
                neutrino::unregister_font(m_font);
            }

            bios_text(const bios_text&) = delete;
            bios_text& operator =(const bios_text&) = delete;

            operator neutrino::font_id() const noexcept {
                return m_font;
            }

        private:
            neutrino::font_id m_font;
    };

    /// A dark bar along the bottom of the screen with @p text centred on it: a tutorial's keys.
    inline void draw_key_bar(neutrino::font_id font, std::string_view text) {
        neutrino::draw_rect_fill(rect{0, screen_h - 16, screen_w, 16}, color{0, 0, 0, 150});
        neutrino::draw_text(point{screen_w / 2, screen_h - 12}, text, font,
                            {.color = text_key, .align = neutrino::text_align::center});
    }

    // ---- the scenery: each part wraps, meeting itself at the left and right edges ----------

    /// The sky with its stars and moon above the horizon, the lake below it. Opaque.
    inline void draw_sky_and_lake() {
        for (int y = 0; y < horizon; ++y) {
            const float t = smooth(static_cast <float>(y) / static_cast <float>(horizon));
            neutrino::draw_rect_fill(rect{0, y, screen_w, 1}, sky_top.mix(sky_low, t));
        }
        for (int y = horizon; y < screen_h; ++y) {
            const float t = static_cast <float>(y - horizon) / static_cast <float>(screen_h - horizon);
            neutrino::draw_rect_fill(rect{0, y, screen_w, 1}, lake_top.mix(lake_low, t));
        }
        std::mt19937 rng{7};                   // the same stars every time
        std::uniform_int_distribution <int> sx(0, screen_w - 1);
        std::uniform_int_distribution <int> sy(0, horizon - 70);
        std::uniform_int_distribution <int> glow(90, 255);
        for (int i = 0; i < 150; ++i) {
            const auto v = static_cast <std::uint8_t>(glow(rng));
            const auto blue = static_cast <std::uint8_t>(std::min(255, v + 30));
            neutrino::draw_point(point{sx(rng), sy(rng)}, color{v, v, blue, 255});
        }
        neutrino::draw_circle_fill(470, 62, 17, moon);
        neutrino::draw_circle_fill(464, 57, 4, moon.mix(sky_low, 0.25f));
        neutrino::draw_circle_fill(476, 70, 3, moon.mix(sky_low, 0.2f));
    }

    /// The height of a ridge at column @p x: three sines whose periods divide the screen's
    /// width, so the ridge meets itself where it wraps.
    [[nodiscard]] inline int ridge(int x, float base, float a1, int k1, float a2, int k2, float a3, int k3) {
        const float u = tau * static_cast <float>(x) / static_cast <float>(screen_w);
        const float height = base + a1 * std::sin(u * static_cast <float>(k1) + 1.0f)
                             + a2 * std::sin(u * static_cast <float>(k2) + 2.0f)
                             + a3 * std::sin(u * static_cast <float>(k3));
        return horizon - static_cast <int>(height);
    }

    /// Mountains with moonlight on their ridge, down to the horizon; transparent above them.
    inline void draw_mountains() {
        for (int x = 0; x < screen_w; ++x) {
            const int top = ridge(x, 72.0f, 26.0f, 2, 14.0f, 5, 6.0f, 13);
            neutrino::draw_line(x, top, x, horizon - 1, mountain);
            neutrino::draw_line(x, top, x, top + 2, mountain_rim);
        }
    }

    [[nodiscard]] inline int hill_top(int x) {
        return ridge(x, 22.0f, 10.0f, 3, 5.0f, 8, 2.0f, 17);
    }

    inline void draw_pine(int x, int ground, int height) {
        neutrino::draw_rect_fill(rect{x - 1, ground - 3, 2, 4}, pine);
        for (int row = 0; row < height; ++row) {
            const int tier = row % (height / 3);      // three tiers, each wider at its foot
            const int half = 1 + tier / 2 + row / 5;
            const int y = ground - height + row;
            neutrino::draw_line(x - half, y, x + half, y, pine);
        }
    }

    /// Hills with pines, down to the horizon; transparent above them.
    inline void draw_hills() {
        for (int x = 0; x < screen_w; ++x) {
            neutrino::draw_line(x, hill_top(x), x, horizon - 1, hill);
        }
        std::mt19937 rng{11};
        std::uniform_int_distribution <int> jitter(-9, 9);
        std::uniform_int_distribution <int> tall(16, 34);
        for (int i = 0; i < 26; ++i) {
            const int x = (i * screen_w / 26 + jitter(rng) + screen_w) % screen_w;
            const int height = tall(rng);
            const int ground = hill_top(x) + 3;
            draw_pine(x, ground, height);
            if (x < 16) {                              // a tree across the edge: on both sides
                draw_pine(x + screen_w, ground, height);
            } else if (x > screen_w - 16) {
                draw_pine(x - screen_w, ground, height);
            }
        }
    }

    /// All the scenery in one picture: sky and lake, mountains, hills.
    inline void draw_scenery() {
        draw_sky_and_lake();
        draw_mountains();
        draw_hills();
    }

    // ---- the world, in world pixels ------------------------------------------------------

    /// How far the boat rises and sinks at @p time seconds, in world pixels.
    [[nodiscard]] inline int bob(float time) {
        return static_cast <int>(std::lround(1.5f * std::sin(time * 2.2f)));
    }

    /// A sailing boat centred on column @p x, its hull on row @p water, sailing to the right
    /// if @p dir is 1 and to the left if -1.
    inline void draw_boat(int x, int water, int dir) {
        const color hull{122, 74, 42, 255};
        for (int row = 0; row < 6; ++row) {
            const int half = 15 - row * 2;
            const color c = row == 0 ? hull.mix(neutrino::colors::white, 0.3f) : hull;
            neutrino::draw_line(x - half, water - 6 + row, x + half, water - 6 + row, c);
        }
        neutrino::draw_line(x, water - 7, x, water - 32, color{200, 190, 170, 255}); // mast
        for (int row = 0; row < 22; ++row) {                                       // sail
            const int width = row * 13 / 22;
            neutrino::draw_line(x + dir, water - 30 + row, x + dir * (1 + width), water - 30 + row,
                                color{232, 226, 210, 255});
        }
        neutrino::draw_rect_fill(rect{dir > 0 ? x - 5 : x + 1, water - 33, 5, 3}, color{220, 60, 60, 255});
        neutrino::draw_rect_fill(rect{x - dir * 12, water - 9, 2, 2}, color{255, 220, 120, 255}); // lantern
    }

    /// Four buoys on the waterline, @p sailed world pixels left of where they started,
    /// wrapping around; their lamps blink.
    inline void draw_buoys(float sailed, float time) {
        constexpr float span = world_w + 40;
        for (int i = 0; i < 4; ++i) {
            const float at = static_cast <float>(i) * span / 4.0f - sailed;
            const int x = static_cast <int>(std::fmod(std::fmod(at, span) + span, span)) - 20;
            const int water = waterline + static_cast <int>(std::lround(std::sin(time * 2.6f + static_cast <float>(i))));
            neutrino::draw_rect_fill(rect{x - 2, water - 6, 5, 6}, color{210, 50, 50, 255});
            neutrino::draw_rect_fill(rect{x - 2, water - 4, 5, 2}, color{235, 235, 235, 255});
            const bool lit = std::fmod(time + static_cast <float>(i) * 0.37f, 1.4f) < 0.5f;
            neutrino::draw_point(point{x, water - 7}, lit ? color{255, 230, 120, 255} : color{90, 70, 40, 255});
        }
    }

    // ---- fireflies, in render units ------------------------------------------------------

    struct firefly {
        point centre{};
        float reach_x{0.0f};
        float reach_y{0.0f};
        float speed_x{0.0f};
        float speed_y{0.0f};
        float phase{0.0f};
    };

    using fireflies = std::array <firefly, 12>;

    /// A dozen fireflies spread over the land, each wandering on a path of its own.
    [[nodiscard]] inline fireflies make_fireflies() {
        fireflies result{};
        std::mt19937 rng{1994};
        std::uniform_real_distribution <float> u(0.0f, 1.0f);
        for (std::size_t i = 0; i < result.size(); ++i) {
            auto& f = result[i];
            const float column = (static_cast <float>(i) + u(rng)) * screen_w / static_cast <float>(result.size());
            f.centre = point{static_cast <int>(column), 110 + static_cast <int>(u(rng) * 90.0f)};
            f.reach_x = 40.0f + 90.0f * u(rng);
            f.reach_y = 25.0f + 45.0f * u(rng);
            f.speed_x = 0.9f + 1.4f * u(rng);
            f.speed_y = 1.1f + 1.6f * u(rng);
            f.phase = tau * u(rng);
        }
        return result;
    }

    /// Each firefly where it is at @p time seconds: a green glow with a pale core.
    inline void draw_fireflies(const fireflies& flies, float time) {
        for (const auto& f : flies) {
            const float x = static_cast <float>(f.centre.x) + f.reach_x * std::sin(time * f.speed_x + f.phase);
            const float y = static_cast <float>(f.centre.y) + f.reach_y * std::sin(time * f.speed_y + 2.0f * f.phase);
            const point p{static_cast <int>(std::lround(x)), static_cast <int>(std::lround(y))};
            neutrino::draw_circle_fill(p.x, p.y, 2, color{150, 200, 60, 255});
            neutrino::draw_rect_fill(rect{p.x - 1, p.y - 1, 2, 2}, color{255, 255, 190, 255});
        }
    }

    // ---- light ---------------------------------------------------------------------------

    /// Warm at the top, rose at the bottom: meant for a @c mod layer, which multiplies the
    /// colours below it by these.
    inline void draw_sunset() {
        const color top{255, 160, 110, 255};
        const color low{230, 130, 190, 255};
        for (int y = 0; y < screen_h; ++y) {
            const float t = static_cast <float>(y) / static_cast <float>(screen_h);
            neutrino::draw_rect_fill(rect{0, y, screen_w, 1}, top.mix(low, t));
        }
    }

    /// White in the middle, dusk at the edges: meant for a @c mul layer, where white leaves
    /// the picture as it is and the darker rings darken it.
    inline void draw_vignette() {
        const color edge{70, 60, 96, 255};
        neutrino::draw_rect_fill(screen, edge);
        constexpr int outer = 380;
        constexpr int inner = 170;
        for (int r = outer; r > inner; r -= 2) {
            const float t = smooth(static_cast <float>(outer - r) / static_cast <float>(outer - inner));
            neutrino::draw_circle_fill(screen_w / 2, screen_h / 2, r, edge.mix(neutrino::colors::white, t));
        }
    }
}
