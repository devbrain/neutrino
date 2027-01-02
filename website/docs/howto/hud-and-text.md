---
title: HUD and text
description: Recipes for a health bar that drains behind a lagging damage bar, pips for lives and ammo, a cooldown pie, a score kept on an on-demand layer, damage numbers that rise from the world, a name plate that stays on screen, blinking text and a bonus count-up, and text with a shadow, an outline and alignment in a box.
---

# HUD and text

A HUD is what a game draws over its world to tell the player how things stand: bars, counters, labels, messages. Each recipe here is a few draw calls in `render()` over numbers the game keeps in `fixed_update()`; the ones that must stay on top of a moving world, or be kept between frames, go on a [layer](../concepts/drawing/layers.md) of their own. Read [The painter](../concepts/drawing/painter.md) and [Text](../concepts/drawing/text.md) first. Each recipe is a program in the repository, in `tutorials/howto/hud_and_text/`, and its code blocks are excerpts of that program: a line `// ...` stands for what a block leaves out. Where a recipe reacts to the game, a timer in the program stands in for the game, marked "the demo" in the code.

| Recipe | What you get | Tools |
|---|---|---|
| [Draw a health bar that drains](#draw-a-health-bar-that-drains) | a bar with a lagging damage trail and a hit flash; pips for lives and ammo | `render_rect`, `color::mix` |
| [Show a cooldown as a pie that fills](#show-a-cooldown-as-a-pie-that-fills) | round and square cooldown icons that fill clockwise | `arc`, `fill_polygon`, the clip |
| [Redraw the score only when it changes](#redraw-the-score-only-when-it-changes) | a score in digit pictures, drawn only when it changes | an on-demand layer, `needs_redraw`, `slice_image` |
| [Pop up damage numbers in the world](#pop-up-damage-numbers-in-the-world) | numbers that rise from where a hit landed and fade | `to_render_coords`, a HUD layer, text alpha |
| [Keep a name plate over a moving thing](#keep-a-name-plate-over-a-moving-thing) | a label that follows a walker and stays on screen | `to_render_coords`, `measure`, `render_size` |
| [Blink a message and count up a bonus](#blink-a-message-and-count-up-a-bonus) | GET READY blinking; time left turning into score | timers in `fixed_update` |
| [Give text a shadow or an outline, and align it](#give-text-a-shadow-or-an-outline-and-align-it) | readable text over a busy picture; text aligned in a box and in columns | `draw_text`, `text_params`, `measure` |

Every scene here runs on a 640 × 360 screen; `screen_w` and `screen_h`, in `screen.hh` beside the programs, are that size. The fonts are the built-in VGA font, `neutrino::font::create(neutrino::bios_font::vga_8x16)`: a font needs a running application, so it is a member of the scene. The engine builds in more, made the same way: the other two BIOS fonts and 136 fonts of DOS libraries and programs, such as `neutrino::font::create(neutrino::xlib_font::var6x8)`, a proportional face 8 rows high; [Text](../concepts/drawing/text.md) lists them. The pictures come from the tutorials' sprite sheet, `tutorials/assets/arcade_platformer.png` in the repository, shipped in an `assets` folder beside the program and loaded from `neutrino::program_folder() / "assets"` ([The program's folder](../concepts/game-files.md#the-programs-folder)).

---

## Draw a health bar that drains

![A wide red boss bar at the top, pale where a hit has just flashed it, with a yellow trail behind it marking the health just lost; a purple egg in the middle; at the bottom a green health bar, five pips for lives with three lit, and twelve thin ammo pips, two full and the third filling.](/img/howto/hud-and-text/health-bar.png)

**The problem.** When a boss takes a hit, its bar should show how much it lost, not just jump. Krypton Egg's boss mode draws two energy bars, and each hit flashes white and fades. Lives and ammo want pips: so many slots, so many lit.

**The idea.** A bar is three rectangles over each other: a dark tray, a light *trail*, and the health. The trail is a second value that holds where the health was for a moment after a hit, then slides down to it, so the player sees the size of the hit. A flash value, 1 at the hit and falling to 0, mixes the bar's colour with white.

- The game keeps the values and advances them in `fixed_update()`; `render()` only reads them.
- The widths are floats in a `render_rect`, so the bar shrinks smoothly, by less than a render pixel a step if it must.
- Pips are a loop of small rectangles: filled for those that are full, an outline for the rest. A `next` fraction fills the slot being reloaded from the bottom.

**The code.** The bar, its drawing and the pips:

```cpp
// A bar of 0..1. `trail` is the lighter bar behind the health: it holds where the
// health was for a moment after a hit, then slides down to it.
struct energy_bar {
    float health = 1.0f;
    float trail = 1.0f;
    float hold = 0.0f;   // seconds before the trail starts to slide
    float flash = 0.0f;  // 1 at a hit, fading to 0

    void hit(float amount) {
        health = std::max(0.0f, health - amount);
        hold = 0.4f;
        flash = 1.0f;
    }

    void advance(float dt) {
        flash = std::max(0.0f, flash - 5.0f * dt);
        if (hold > 0.0f) {
            hold -= dt;
        } else {
            trail = std::max(health, trail - 0.5f * dt);   // half the bar a second
        }
    }
};

void draw_energy_bar(neutrino::render_rect r, const energy_bar& b, neutrino::color fill) {
    const neutrino::render_rect in{r.x + 2, r.y + 2, r.w - 4, r.h - 4};
    neutrino::draw_rect_fill(r, neutrino::color{16, 14, 22});                        // the tray
    neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.trail, in.h},
                             neutrino::color{250, 214, 140});                          // just lost
    neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.health, in.h},
                             fill.mix(neutrino::colors::white, b.flash));              // what is left
    neutrino::draw_rect_fill(neutrino::render_rect{in.x, in.y, in.w * b.health, 2.0f},
                             neutrino::color{255, 255, 255, 70});                      // a lit top edge
    neutrino::draw_rect(r, neutrino::color{230, 230, 240});
}

// `count` pips in a row, the first `full` lit; `next` (0..1) fills the pip after them.
void draw_pips(neutrino::point at, neutrino::dim pip, int gap, int count, int full, float next,
               neutrino::color on) {
    for (int i = 0; i < count; ++i) {
        const neutrino::rect r{at.x + i * (pip.width + gap), at.y, pip.width, pip.height};
        neutrino::draw_rect_fill(r, neutrino::color{16, 14, 22});
        if (i < full) {
            neutrino::draw_rect_fill(r, on);
        } else if (i == full && next > 0.0f) {
            const int h = static_cast <int>(static_cast <float>(r.h) * next);
            neutrino::draw_rect_fill(neutrino::rect{r.x, r.y + r.h - h, r.w, h}, on * 0.6f);
        }
        neutrino::draw_rect(r, i < full ? on * 1.4f : on * 0.5f);
    }
}
```

The scene draws a boss bar, a player bar and two rows of pips:

```cpp
class health_bar_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            const float s = dt.count();
            m_boss.advance(s);
            m_player.advance(s);

            // The demo: a timer stands in for the game's hits and shots.
            m_clock += s;
            if (m_clock >= 0.9f) {
                m_clock -= 0.9f;
                static constexpr std::array <float, 5> hits{0.12f, 0.05f, 0.16f, 0.08f, 0.1f};
                m_boss.hit(hits[m_hits % hits.size()]);
                if (m_hits % 2 == 1) {
                    m_player.hit(0.07f);
                }
                ++m_hits;
            }
            fire_and_reload(s);
            // A bar whose trail has run out fills up again, so the demo goes on.
            if (m_boss.trail <= 0.0f) {
                m_boss = energy_bar{};
            }
            if (m_player.trail <= 0.0f) {
                m_player = energy_bar{};
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{44, 52, 78});
            draw_boss();
            neutrino::draw_text(neutrino::point{40, 28}, "KRYPTON BOSS", m_font,
                                {.color = neutrino::color{250, 214, 140}});
            draw_energy_bar(neutrino::render_rect{40.0f, 48.0f, 560.0f, 18.0f}, m_boss,
                            neutrino::color{214, 40, 52});

            neutrino::draw_text(neutrino::point{40, 268}, "HEALTH", m_font);
            draw_energy_bar(neutrino::render_rect{40.0f, 288.0f, 200.0f, 14.0f}, m_player,
                            neutrino::color{60, 200, 110});
            neutrino::draw_text(neutrino::point{280, 268}, "LIVES", m_font);
            draw_pips(neutrino::point{280, 288}, neutrino::dim{14, 14}, 4, 5, m_lives, 0.0f,
                      neutrino::color{240, 90, 110});
            neutrino::draw_text(neutrino::point{420, 268}, "AMMO", m_font);
            draw_pips(neutrino::point{420, 284}, neutrino::dim{6, 22}, 3, clip, m_ammo, m_reload,
                      neutrino::color{250, 200, 70});
        }

    private:
        static constexpr int clip = 12;   // the rounds the gun holds
        // ... draw_boss() and fire_and_reload(): the demo's egg and gun.
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        energy_bar m_boss;
        energy_bar m_player;
        int m_lives = 3;
        int m_ammo = clip;
        float m_reload = 0.0f;       // 0..1 of the round being loaded
        bool m_reloading = false;
        float m_gun = 0.0f;          // seconds since the last shot
        float m_clock = 0.0f;        // seconds since the last hit
        std::size_t m_hits = 0;
};
```

The full source is `tutorials/howto/hud_and_text/health_bar.cc`; `neutrino_howto 11` opens it, and Escape goes back to the cards.

**Notes.**

- `std::max(health, ...)` keeps the trail from sliding below the health. After a heal it pulls the trail up with the health once the hold is over; until then the health bar covers it.
- Tune the feel with two numbers: how long the trail holds (0.4 s here) and how fast it slides (half the bar a second).
- `color::mix` blends all four channels; `on * 1.4f` brightens a colour and saturates at 255, and leaves alpha alone.
- Over a scrolling or shaking world, draw the bars on a HUD layer declared after the world's, so they stay put and on top. [Layers](../concepts/drawing/layers.md) explains the order.

---

## Show a cooldown as a pie that fills

![Four round ability icons Q, W, E and R: Q full and glowing, the others filled clockwise from twelve o'clock to different amounts over a dark disc. Below them the same four as square icons: Q plain, the other three under a dark shadow that unwinds clockwise, with the seconds left in the corner.](/img/howto/hud-and-text/cooldown.png)

**The problem.** An ability that has been used must wait before it can be used again, and its icon should show how long: the familiar clockwise sweep.

**The idea.** A pie is a filled polygon: the points of an arc, plus the centre. `arc(centre, radius, from_degrees, to_degrees)` gives the points of a circle's arc, clockwise, with angles measured clockwise from three o'clock, so twelve o'clock is −90°. `fill_polygon` fills it, convex or not, so a pie of more than half a circle is fine.

- **Round:** a dark disc, then the charged part as a pie from 0 to `charged()`. Ready, a larger disc behind it pulses.
- **Square:** the icon, then a translucent pie over the part still charging, from `charged()` to 1. The pie's radius is the icon's width, so it covers the corners, and a [clip](../concepts/drawing/painter.md#the-clip) cuts it to the icon.
- A whole turn's arc ends on its first point, so the pie would fold over itself, which `fill_polygon` refuses with an exception; `fill_pie` draws a whole circle with `ellipse` instead.

**The code.**

```cpp
// A pie from twelve o'clock, clockwise, `from` to `to` of the way round (0..1).
void fill_pie(neutrino::render_pos centre, float radius, float from, float to, neutrino::color c) {
    if (to - from >= 1.0f) {
        neutrino::fill_polygon(neutrino::ellipse(centre, radius, radius), c);
        return;
    }
    if (to <= from) {
        return;
    }
    std::vector <neutrino::render_pos> points = neutrino::arc(centre, radius, -90.0f + 360.0f * from,
                                                              -90.0f + 360.0f * to);
    points.push_back(centre);
    neutrino::fill_polygon(points, c);
}

struct ability {
    const char* key;
    float cooldown;      // seconds
    float left = 0.0f;   // seconds until it is ready again
    neutrino::color colour;

    [[nodiscard]] float charged() const { return 1.0f - left / cooldown; }   // 0..1
};

class cooldown_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            m_time += dt.count();
            for (ability& a : m_abilities) {
                a.left = std::max(0.0f, a.left - dt.count());
            }
            // The demo: each ability is used again two seconds after it is ready.
            for (std::size_t i = 0; i < m_abilities.size(); ++i) {
                ability& a = m_abilities[i];
                m_idle[i] = a.left > 0.0f ? 0.0f : m_idle[i] + dt.count();
                if (m_idle[i] >= 2.0f) {
                    a.left = a.cooldown;
                }
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{30, 34, 48});
            for (std::size_t i = 0; i < m_abilities.size(); ++i) {
                const float x = 120.0f + 130.0f * static_cast <float>(i);
                draw_round_cooldown(neutrino::render_pos{x, 110.0f}, m_abilities[i]);
                draw_square_cooldown(neutrino::rect{static_cast <int>(x) - 32, 210, 64, 64}, m_abilities[i]);
            }
        }

    private:
        // A dark disc that the charge fills clockwise; ready, it glows.
        void draw_round_cooldown(neutrino::render_pos c, const ability& a) {
            constexpr float r = 36.0f;
            const bool ready = a.left <= 0.0f;
            if (ready) {
                const float pulse = 0.5f + 0.5f * std::sin(m_time * 6.0f);
                fill_pie(c, r + 4.0f + 3.0f * pulse, 0.0f, 1.0f, a.colour * 0.5f);
            }
            fill_pie(c, r, 0.0f, 1.0f, neutrino::color{14, 16, 24});
            fill_pie(c, r, 0.0f, a.charged(), ready ? a.colour : a.colour * 0.55f);
            neutrino::draw_text(neutrino::point{static_cast <int>(c.x), static_cast <int>(c.y) - 16}, a.key,
                                m_font, {.align = neutrino::text_align::center, .scale = 2.0f});
        }

        // A square icon under a shadow that unwinds clockwise; the clip keeps the
        // shadow's pie, larger than the icon, inside it.
        void draw_square_cooldown(neutrino::rect icon, const ability& a) {
            neutrino::draw_rect_fill(icon, a.colour);
            neutrino::draw_text(neutrino::point{icon.x + icon.w / 2, icon.y + icon.h / 2 - 16}, a.key, m_font,
                                {.color = neutrino::color{20, 20, 30}, .align = neutrino::text_align::center,
                                 .scale = 2.0f});
            if (a.left > 0.0f) {
                const neutrino::render_rect box = neutrino::to_render_rect(icon);
                const neutrino::render_pos centre{box.x + box.w / 2.0f, box.y + box.h / 2.0f};
                neutrino::painter_state s = neutrino::get_painter_state();
                s.clip = icon;
                WITH_STATE(s) {
                    fill_pie(centre, static_cast <float>(icon.w), a.charged(), 1.0f, neutrino::color{0, 0, 0, 170});
                }
                const std::string seconds = std::to_string(static_cast <int>(std::ceil(a.left)));
                neutrino::draw_text(neutrino::point{icon.x + icon.w - 4, icon.y + icon.h - 20}, seconds, m_font,
                                    {.align = neutrino::text_align::right});
            }
            neutrino::draw_rect(icon, neutrino::color{230, 230, 240});
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        std::array <ability, 4> m_abilities{{
            {"Q", 3.0f, 0.0f, neutrino::color{90, 170, 250}},
            {"W", 5.0f, 2.2f, neutrino::color{250, 150, 60}},
            {"E", 4.0f, 2.9f, neutrino::color{120, 220, 120}},
            {"R", 8.0f, 7.0f, neutrino::color{220, 110, 230}},
        }};
        std::array <float, 4> m_idle{};   // seconds each has been ready
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/hud_and_text/cooldown.cc`; `neutrino_howto 12` opens it, and Escape goes back to the cards.

**Notes.**

- `draw_circle_fill` rounds its centre and radius to whole pixels; `fill_polygon(ellipse(...))` draws a disc at any position and size.
- The curve functions return points within `curve_tolerance` (a quarter pixel) of the true circle: a few dozen points for these sizes, so a pie is a few dozen triangles.
- To fill counter-clockwise instead, end the pie at twelve o'clock: `fill_pie(c, r, 1.0f - charged, 1.0f, ...)`.
- `WITH_STATE(s)` puts the caller's state back after the block, so the clip ends with it.

---

## Redraw the score only when it changes

![A dark HUD strip across the top with SCORE 0001250 and HI 0025000 in large white digits with a dark outline; below it yellow dots drifting over blue; at the bottom, frames 200, HUD drawn 6 times.](/img/howto/hud-and-text/score.png)

**The problem.** The score changes a few times a second at most, the screen sixty times. Krypton Egg's original drew its score digits only when the score changed; a HUD redrawn every frame does that work for nothing.

**The idea.** Put the HUD on a layer declared with `redraw_mode::on_demand`. Such a layer keeps its picture between frames, and a frame that does not push it shows what it had. Draw into it when what it shows changed, or when `needs_redraw(id)` says it lost its picture (its first frame, a window resize, a lost device). Start with `clear()`, as an on-demand layer is never cleared for you.

The digits are pictures: ten 8 × 8 cells of the sheet, cut with `slice_image`, packed with `build_atlas` and drawn three times their size. `draw_number` draws the last digit first, dividing by ten as it goes, so leading zeros come free.

**The code.**

```cpp
// The digits of the sheet: 0-5 in a row at (0, 144), 6-9 in the row below, 8 x 8 each.
[[nodiscard]] neutrino::image_atlas digit_pictures() {
    const neutrino::image sheet =
        neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
    std::array <neutrino::rect, 10> cells;
    for (int d = 0; d < 10; ++d) {
        cells[static_cast <std::size_t>(d)] = neutrino::rect{(d % 6) * 8, 144 + d / 6 * 8, 8, 8};
    }
    return neutrino::build_atlas(neutrino::slice_image(sheet, cells));
}

// Nearest, for crisp pixels; digit_pictures() makes the atlas again if the GPU loses it.
[[nodiscard]] neutrino::atlas load_digits() {
    return neutrino::atlas::create(digit_pictures(), neutrino::atlas_texture_format::automatic,
                                   neutrino::texture_filter::nearest, digit_pictures);
}

class score_scene final : public neutrino::base_scene {
    public:
        void add_score(int points) {
            m_score += points;
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            m_time += dt.count();
            // The demo: a timer stands in for the game's scoring.
            m_clock += dt.count();
            if (m_clock >= 0.6f) {
                m_clock -= 0.6f;
                add_score(250);
            }
        }

        void render() override {
            ++m_frames;
            WITH_LAYER(m_world) {
                draw_world();
            }
            // The HUD is kept between frames: drawn again only when the score
            // changed, or when the layer lost its picture.
            if (m_score != m_drawn_score || neutrino::needs_redraw(m_hud)) {
                WITH_LAYER(m_hud) {
                    neutrino::clear();
                    draw_hud();
                }
                m_drawn_score = m_score;
                ++m_hud_draws;
            }
        }

    private:
        void draw_hud() {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, 40}, neutrino::color{12, 12, 20, 220});
            neutrino::draw_text(neutrino::point{16, 12}, "SCORE", m_font);
            draw_number(neutrino::point{72, 8}, m_score, 7, 3.0f);
            neutrino::draw_text(neutrino::point{420, 12}, "HI", m_font);
            draw_number(neutrino::point{448, 8}, std::max(m_score, 25000), 7, 3.0f);
        }

        // `value` in `width` digits, leading zeros included, each digit a picture.
        void draw_number(neutrino::point at, int value, int width, float scale) {
            const int step = static_cast <int>(8.0f * scale);
            for (int i = width - 1; i >= 0; --i) {
                neutrino::draw_picture(neutrino::point{at.x + i * step, at.y},
                                       m_digits.address(static_cast <std::size_t>(value % 10)), {.scale = scale});
                value /= 10;
            }
        }

        void draw_world() {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{40, 70, 110});
            for (int i = 0; i < 12; ++i) {
                const float speed = 30.0f + 7.0f * static_cast <float>(i);   // render units a second
                const float x = std::fmod(static_cast <float>(i) * 61.0f + m_time * speed,
                                          static_cast <float>(screen_w + 40)) - 20.0f;
                neutrino::draw_circle_fill(neutrino::render_pos{x, 90.0f + 19.0f * static_cast <float>(i)}, 10.0f,
                                           neutrino::color{240, 200, 90});
            }
            // Drawn every frame, on the world layer: how often each layer was drawn.
            const std::string stats = "frames " + std::to_string(m_frames) + "   HUD drawn " +
                                      std::to_string(m_hud_draws) + " times";
            neutrino::draw_text(neutrino::point{16, screen_h - 24}, stats, m_font);
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_hud = declare_layer({.redraw = neutrino::redraw_mode::on_demand});
        neutrino::atlas m_digits = load_digits();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        int m_score = 0;
        int m_drawn_score = 0;
        int m_frames = 0;
        int m_hud_draws = 0;
        float m_time = 0.0f;
        float m_clock = 0.0f;
};
```

The full source is `tutorials/howto/hud_and_text/score.cc`; `neutrino_howto 13` opens it, and Escape goes back to the cards.

**Notes.**

- The scene keeps what the HUD shows now (`m_drawn_score`) and compares. With several values, keep them in a struct with a defaulted `operator==` and compare the whole struct.
- The world layer is redrawn every frame and the HUD layer six times in the screenshot: the line at the bottom is drawn on the world layer and counts both.
- `texture_filter::nearest` keeps the digits crisp at three times their size; an atlas's default, `linear`, would blur them. The last argument of `atlas::create` makes the atlas again if the GPU loses it ([Pictures and textures](../concepts/drawing/pictures-and-textures.md)).
- An on-demand layer keeps a texture the size of the window for as long as the scene lives. For a HUD drawn every frame anyway, an every-frame layer is simpler.

---

## Pop up damage numbers in the world

![Three creatures standing on grass, a ghost, a pumpkin and a berry. Over the pumpkin a large yellow 20, a critical hit; over the ghost a white 24 and over the berry a fading 28, each with a dark shadow.](/img/howto/hud-and-text/floating-numbers.png)

**The problem.** A hit shows its damage as a number that jumps out of the target, rises and fades. The number belongs to a place in the world, so it must follow the camera, but it should not grow with the camera's zoom.

**The idea.** Keep each number with the *world* position it rose from and its age. Draw it on a HUD layer at `to_render_coords(p.at, m_cam)`: where the camera shows that world point now. The rise is added in render units, after the projection, so a number rises the same distance at any zoom, and the text keeps its own size because a draw at a `point` does not go through the camera. `draw_text` at a `world_pos` keeps the font's size too, but a rise added there is in world pixels and grows with the zoom.

- The rise slows as it goes: `1 - (1 - t)²` is fast at first and flat at the end.
- The fade is the alpha of the text's colour: `text_params::color` multiplies the glyphs, alpha included.
- A shadow, the same text one font pixel down and right in black, keeps it readable over the sky and the grass.
- Ages advance in `fixed_update()`, and `std::erase_if` drops the numbers that are done.

**The code.** The world the numbers float over, in `creatures.hh`, which the next recipe shares:

```cpp
// Three pictures of the sheet, held by their feet: a ghost, a pumpkin, a berry.
[[nodiscard]] inline neutrino::image_atlas creature_pictures() {
    const neutrino::image sheet =
        neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
    const std::array <neutrino::rect, 3> cells{{{96, 0, 16, 16}, {144, 0, 16, 16}, {144, 64, 16, 16}}};
    return neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre));
}

[[nodiscard]] inline neutrino::atlas load_creatures() {
    return neutrino::atlas::create(creature_pictures(), neutrino::atlas_texture_format::automatic,
                                   neutrino::texture_filter::nearest, creature_pictures);
}

inline constexpr float ground_y = 200.0f;   // world pixels

// The grass from the ground line down, where the camera shows it.
inline void draw_ground(const neutrino::camera& cam) {
    const neutrino::render_pos top = neutrino::to_render_coords(neutrino::world_pos{0.0f, ground_y}, cam);
    neutrino::draw_rect_fill(neutrino::render_rect{0.0f, top.y, static_cast <float>(screen_w), screen_h - top.y},
                             neutrino::color{70, 110, 60});
    neutrino::draw_rect_fill(neutrino::render_rect{0.0f, top.y, static_cast <float>(screen_w), 4.0f},
                             neutrino::color{120, 180, 90});
}
```

The numbers:

```cpp
// A number that rises from where something was hit, and fades.
struct popup {
    neutrino::world_pos at;
    std::string text;
    neutrino::color colour;
    float scale;
    float age = 0.0f;   // seconds
};

constexpr float popup_life = 1.0f;   // seconds

class floating_numbers_scene final : public neutrino::base_scene {
    public:
        void spawn(neutrino::world_pos at, int amount, bool critical) {
            m_popups.push_back({at, std::to_string(amount),
                                critical ? neutrino::color{255, 220, 60} : neutrino::colors::white,
                                critical ? 2.0f : 1.0f});
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            for (popup& p : m_popups) {
                p.age += dt.count();
            }
            std::erase_if(m_popups, [](const popup& p) { return p.age >= popup_life; });

            // The demo: the camera drifts, and a hit lands every 0.3 s.
            m_time += dt.count();
            m_cam.target = neutrino::world_pos{160.0f + 40.0f * std::sin(m_time * 0.7f), 175.0f};
            m_clock += dt.count();
            if (m_clock >= 0.3f) {
                m_clock -= 0.3f;
                const std::size_t who = m_hits % m_creatures.size();
                const neutrino::world_pos head{m_creatures[who].x + static_cast <float>(m_hits % 3) * 3.0f - 3.0f,
                                               ground_y - 18.0f};
                spawn(head, 7 + static_cast <int>((m_hits * 37) % 41), m_hits % 4 == 3);
                ++m_hits;
            }
        }

        void render() override {
            WITH_LAYER(m_world) {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{120, 170, 220});
                neutrino::set_camera(m_cam);
                draw_ground(m_cam);
                for (std::size_t i = 0; i < m_creatures.size(); ++i) {
                    neutrino::draw_picture(m_creatures[i], m_sheet.address(i));
                }
            }
            WITH_LAYER(m_hud) {
                for (const popup& p : m_popups) {
                    draw_popup(p);
                }
            }
        }

    private:
        void draw_popup(const popup& p) {
            const float t = p.age / popup_life;                              // 0..1
            const float rise = 36.0f * (1.0f - (1.0f - t) * (1.0f - t));     // fast, then slower
            const float fade = std::clamp((1.0f - t) / 0.4f, 0.0f, 1.0f);    // the last 40% fades
            const neutrino::render_pos at = neutrino::to_render_coords(p.at, m_cam);
            const neutrino::point place{static_cast <int>(std::lround(at.x)),
                                        static_cast <int>(std::lround(at.y - rise))};
            const auto alpha = static_cast <std::uint8_t>(255.0f * fade);
            const int shadow = static_cast <int>(p.scale);
            neutrino::draw_text(neutrino::point{place.x + shadow, place.y + shadow}, p.text, m_font,
                                {.color = neutrino::color{0, 0, 0, alpha}, .align = neutrino::text_align::center,
                                 .scale = p.scale});
            neutrino::color c = p.colour;
            c.a = alpha;
            neutrino::draw_text(place, p.text, m_font,
                                {.color = c, .align = neutrino::text_align::center, .scale = p.scale});
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_hud = declare_layer();
        neutrino::atlas m_sheet = load_creatures();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        neutrino::camera m_cam{.target = neutrino::world_pos{160.0f, 175.0f}, .zoom = 3.0f};
        std::array <neutrino::world_pos, 3> m_creatures{{{110.0f, ground_y},
                                                         {160.0f, ground_y},
                                                         {210.0f, ground_y}}};
        std::vector <popup> m_popups;
        float m_time = 0.0f;
        float m_clock = 0.0f;
        std::size_t m_hits = 0;
};
```

The full source is `tutorials/howto/hud_and_text/floating_numbers.cc`, its world in `creatures.hh` beside it; `neutrino_howto 14` opens it, and Escape goes back to the cards.

**Notes.**

- `to_render_coords` reads the size of the target bound at the call: the layer being drawn inside `render()`, the render size elsewhere. For a layer of its own size, call it inside that layer's `WITH_LAYER`, as here.
- `draw_text` at a `point` puts the text on whole render pixels, so the position is rounded once with `std::lround`.
- A label that stays on its world point without rising, such as a price over an item, needs no conversion: `draw_text(p.at, p.text, m_font, {.align = neutrino::text_align::center})` draws it at the `world_pos`, through the camera `render()` set for the world, at the font's own size.
- Keep text scales whole for a pixel font: 2 doubles every font pixel, 1.5 would make uneven ones. An antialiased scalable font, such as a TrueType one, takes any scale: its text is drawn again from the face at the scaled size, so it stays sharp.
- Many hits in one place stack their numbers on top of each other. A small sideways offset per hit, as the demo does, or a rise that starts above the last number, spreads them.

---

## Keep a name plate over a moving thing

![A pumpkin in the middle of the screen with the plate Sir Pumpkin over it; at the left edge a plate Gloop with a yellow arrow pointing left, at the right edge a plate Berry with an arrow pointing right: both walkers have left the screen.](/img/howto/hud-and-text/name-plate.png)

**The problem.** Names over characters, a marker over a quest giver: the label follows its owner through the world. When the owner walks off the screen the label should stay at the edge, pointing the way.

**The idea.** Project the owner's head with `to_render_coords`, centre the plate above it, then clamp the plate's rectangle into the screen with `std::clamp`. If clamping moved it sideways, the owner is off that side: draw an arrow there.

- `measure(name, font)` gives the text's size, so the plate fits its name.
- `render_size()` is the size of the screen in render units: 640 × 360 here, whatever the window.
- The margin leaves room for the arrow, so it never pokes past the edge.

**The code.** `load_creatures()`, `ground_y` and `draw_ground()` come from `creatures.hh`, the previous recipe's world.

```cpp
struct walker {
    std::string name;
    neutrino::world_pos feet;
    std::size_t picture;
};

class name_plate_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            // The demo: the camera follows the middle walker; the others wander off and back.
            m_time += dt.count();
            const float wander = 150.0f * std::sin(m_time * 0.5f);
            m_walkers[0].feet.x = 120.0f - wander;
            m_walkers[1].feet.x = 160.0f + 20.0f * std::sin(m_time * 1.3f);
            m_walkers[2].feet.x = 200.0f + wander;
            m_cam.target = neutrino::world_pos{m_walkers[1].feet.x, 175.0f};
        }

        void render() override {
            WITH_LAYER(m_world) {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{60, 60, 96});
                neutrino::set_camera(m_cam);
                draw_ground(m_cam);
                for (const walker& w : m_walkers) {
                    neutrino::draw_picture(w.feet, m_sheet.address(w.picture));
                }
            }
            WITH_LAYER(m_hud) {
                for (const walker& w : m_walkers) {
                    draw_name_plate(neutrino::world_pos{w.feet.x, w.feet.y - 18.0f}, w.name);
                }
            }
        }

    private:
        // The name centred above `head`, kept `margin` inside the screen; pinned to a
        // side, an arrow points to where the walker is.
        void draw_name_plate(neutrino::world_pos head, std::string_view name) {
            constexpr int margin = 14;   // room for the arrow
            const neutrino::dim screen = neutrino::render_size();
            const neutrino::dim text = neutrino::measure(name, m_font);
            const int w = text.width + 12;
            const int h = text.height + 6;
            const neutrino::render_pos p = neutrino::to_render_coords(head, m_cam);
            const int want_x = static_cast <int>(std::lround(p.x)) - w / 2;
            const int want_y = static_cast <int>(std::lround(p.y)) - h;
            const int x = std::clamp(want_x, margin, screen.width - margin - w);
            const int y = std::clamp(want_y, margin, screen.height - margin - h);

            neutrino::draw_rect_fill(neutrino::rect{x, y, w, h}, neutrino::color{0, 0, 0, 170});
            neutrino::draw_text(neutrino::point{x + 6, y + 3}, name, m_font);
            if (x != want_x) {
                const float side = x > want_x ? static_cast <float>(x) - 2.0f : static_cast <float>(x + w) + 2.0f;
                const float dir = x > want_x ? -1.0f : 1.0f;
                const float mid = static_cast <float>(y) + static_cast <float>(h) / 2.0f;
                const std::array <neutrino::render_pos, 3> arrow{{{side, mid - 7.0f},
                                                                  {side + 8.0f * dir, mid},
                                                                  {side, mid + 7.0f}}};
                neutrino::fill_polygon(arrow, neutrino::color{255, 220, 60});
            }
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_hud = declare_layer();
        neutrino::atlas m_sheet = load_creatures();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        neutrino::camera m_cam{.target = neutrino::world_pos{160.0f, 175.0f}, .zoom = 3.0f};
        std::array <walker, 3> m_walkers{{{"Gloop", {120.0f, ground_y}, 0},
                                          {"Sir Pumpkin", {160.0f, ground_y}, 1},
                                          {"Berry", {200.0f, ground_y}, 2}}};
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/hud_and_text/name_plate.cc`; `neutrino_howto 15` opens it, and Escape goes back to the cards.

**Notes.**

- The same clamp keeps any popup inside the screen: a menu opened at the pointer, a tooltip, a speech bubble. [Panels and menus](./panels-and-menus.md) flips a tooltip below its target when there is no room above.
- Clamping `y` too keeps a plate on screen when its owner falls out of the bottom; give it an arrow that way as well if your game scrolls up and down.
- Plates of characters standing close overlap. Draw them in the order you sort the characters in, so the nearest one's plate lies on top.

---

## Blink a message and count up a bonus

![A black status bar at the top with GET READY in yellow; a LEVEL COMPLETE panel below with TIME 5 in red and SCORE 16500.](/img/howto/hud-and-text/blink-and-count.png)

**The problem.** brix's status bar blinks GET READY ten times in three seconds before a level starts. At a level's end, the time left turns into score at a steady rate, counted up in front of the player.

**The idea.** Both are timers kept in `fixed_update()` and read in `render()`.

- **Blinking** is a remainder: with ten blinks in three seconds, each blink is 0.3 s, and the text shows in the first half of each, while `fmod(t, 0.3) < 0.15`.
- **Counting up** is an accumulator. Each fixed step adds its time to a clock; while the clock holds a whole step of the count, one second of time becomes 50 points. The rate is the same at any frame rate, and a slow frame catches up instead of slowing the count.
- Under ten seconds the time turns red, as brix's clock does in its last thirty.

**The code.**

```cpp
class blink_and_count_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
            m_ready_time += dt.count();
            if (m_time_left > 0) {
                // Remaining time becomes score at a fixed rate, whatever the frame rate.
                m_bonus_clock += dt.count();
                while (m_bonus_clock >= bonus_step && m_time_left > 0) {
                    m_bonus_clock -= bonus_step;
                    --m_time_left;
                    m_score += points_per_second;
                }
            }
            // The demo: six seconds in, the message and the count start again.
            if (m_ready_time >= 6.0f) {
                start();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{34, 40, 70});

            // A status bar: GET READY blinks 10 times in 3 seconds, then goes.
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, 40}, neutrino::colors::black);
            if (m_ready_time < 3.0f && std::fmod(m_ready_time, 0.3f) < 0.15f) {
                neutrino::draw_text(neutrino::point{screen_w / 2, 4}, "GET READY", m_font,
                                    {.color = neutrino::color{255, 220, 60}, .align = neutrino::text_align::center,
                                     .scale = 2.0f});
            }

            // A panel: the time left turns into score.
            const neutrino::rect panel{170, 110, 300, 150};
            neutrino::draw_rect_fill(panel, neutrino::color{0, 0, 0, 180});
            neutrino::draw_rect(panel, neutrino::color{200, 200, 220});
            neutrino::draw_text(neutrino::point{320, 126}, "LEVEL COMPLETE", m_font,
                                {.color = neutrino::color{250, 214, 140}, .align = neutrino::text_align::center,
                                 .scale = 2.0f});
            const neutrino::color time_colour = m_time_left < 10 ? neutrino::color{240, 70, 70}
                                                                 : neutrino::colors::white;
            neutrino::draw_text(neutrino::point{200, 180}, "TIME", m_font, {.scale = 2.0f});
            neutrino::draw_text(neutrino::point{440, 180}, std::to_string(m_time_left), m_font,
                                {.color = time_colour, .align = neutrino::text_align::right, .scale = 2.0f});
            neutrino::draw_text(neutrino::point{200, 216}, "SCORE", m_font, {.scale = 2.0f});
            neutrino::draw_text(neutrino::point{440, 216}, std::to_string(m_score), m_font,
                                {.align = neutrino::text_align::right, .scale = 2.0f});
        }

    private:
        static constexpr float bonus_step = 1.0f / 30.0f;   // 30 seconds of time a second
        static constexpr int points_per_second = 50;
        static constexpr int level_time = 87;      // seconds left when the level ends
        static constexpr int level_score = 12400;  // the score then

        // GET READY from the start, and the count from the level's end.
        void start() {
            m_ready_time = 0.0f;
            m_time_left = level_time;
            m_score = level_score;
            m_bonus_clock = 0.0f;
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_ready_time = 0.0f;
        int m_time_left = level_time;
        int m_score = level_score;
        float m_bonus_clock = 0.0f;
};
```

The full source is `tutorials/howto/hud_and_text/blink_and_count.cc`; `neutrino_howto 16` opens it, and Escape goes back to the cards.

**Notes.**

- Let a key end the count at once: add `m_time_left * points_per_second` to the score and set the time to 0.
- A tick of sound per step, or one every few steps, makes the count feel faster than it is.
- The blink reads a clock kept in `fixed_update()`, so under a pause scene with `pauses_below` ([Scenes](../concepts/scenes.md)) the message holds still instead of blinking on.
- `text_align::right` keeps the numbers' last digits in one column as they grow.

---

## Give text a shadow or an outline, and align it

![Over blue and grey stripes: PLAIN in yellow, hard to read; SHADOW in yellow with a black shadow below and to the right; OUTLINE in yellow with a dark purple outline. Below, three boxes with the same sentence aligned left, centred and right; at the bottom a table of three names on the left and scores aligned on the right.](/img/howto/hud-and-text/text-effects.png)

**The problem.** Text over a busy picture is hard to read, and text in a box should sit where the layout says: centred under a title, right-aligned in a column of numbers.

**The idea.** A shadow and an outline are the same text drawn more than once: first in a dark colour, moved by one font pixel, then the text itself on top.

- **Shadow:** once down and right, then the text. Two draws.
- **Outline:** at the eight neighbours, then the text. Nine draws.
- One font pixel of a bitmap font is `scale` render units: 3 for text drawn three times its size. An antialiased scalable font is drawn again at the scaled size and has no font pixels to move by; `scale` render units still give a shadow and an outline that grow with the text.

Alignment is `text_params::align`. At a point, the point holds the text: its `x` is the left edge of the text, its centre or its right edge, and `y` its top. In a box, `draw_text(rect, ...)` wraps the text to the box's width and aligns each line within it. To centre the block from top to bottom, `measure` it with the same width and move it down by half the space left.

**The code.**

```cpp
class text_effects_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            // ... Escape goes back to the cards.
        }

        void render() override {
            draw_busy_backdrop();

            const neutrino::text_params title{.color = neutrino::color{255, 214, 90},
                                              .align = neutrino::text_align::center, .scale = 3.0f};
            neutrino::draw_text(neutrino::point{110, 24}, "PLAIN", m_font, title);
            // A drop shadow: the text in black one font pixel down and right, then the text.
            draw_text_shadowed(neutrino::point{320, 24}, "SHADOW", title);
            // An outline: the text in a dark colour at the eight neighbours, then the text.
            draw_text_outlined(neutrino::point{530, 24}, "OUTLINE", title, neutrino::color{40, 10, 60});

            // Aligned in a box, and centred in it from top to bottom.
            const std::string_view words = "Each line of this text is aligned within the box.";
            const std::array <neutrino::text_align, 3> aligns{neutrino::text_align::left,
                                                              neutrino::text_align::center,
                                                              neutrino::text_align::right};
            for (std::size_t i = 0; i < aligns.size(); ++i) {
                const neutrino::rect box{20 + static_cast <int>(i) * 205, 100, 190, 110};
                draw_text_in_box(box, words, {.align = aligns[i]});
            }

            // A table: names left-aligned, numbers right-aligned on one edge.
            const std::array <std::pair <std::string_view, int>, 3> rows{
                {{"ACE", 125000}, {"ZED", 98250}, {"KIT", 7400}}};
            const neutrino::rect table{180, 236, 280, 96};
            neutrino::draw_rect_fill(table, neutrino::color{0, 0, 0, 190});
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const int y = table.y + 12 + static_cast <int>(i) * 26;
                neutrino::draw_text(neutrino::point{table.x + 16, y}, rows[i].first, m_font);
                neutrino::draw_text(neutrino::point{table.x + table.w - 16, y}, std::to_string(rows[i].second),
                                    m_font, {.align = neutrino::text_align::right});
            }
        }

    private:
        void draw_text_shadowed(neutrino::point at, std::string_view text, const neutrino::text_params& p) {
            const int px = static_cast <int>(p.scale);   // one font pixel
            neutrino::text_params shadow = p;
            shadow.color = neutrino::color{0, 0, 0, 200};
            neutrino::draw_text(neutrino::point{at.x + px, at.y + px}, text, m_font, shadow);
            neutrino::draw_text(at, text, m_font, p);
        }

        void draw_text_outlined(neutrino::point at, std::string_view text, const neutrino::text_params& p,
                                neutrino::color outline) {
            const int px = static_cast <int>(p.scale);
            neutrino::text_params edge = p;
            edge.color = outline;
            for (int dy = -px; dy <= px; dy += px) {
                for (int dx = -px; dx <= px; dx += px) {
                    if (dx != 0 || dy != 0) {
                        neutrino::draw_text(neutrino::point{at.x + dx, at.y + dy}, text, m_font, edge);
                    }
                }
            }
            neutrino::draw_text(at, text, m_font, p);
        }

        // The text wrapped to the box's width, each line aligned as `p` says, the block
        // centred from top to bottom.
        void draw_text_in_box(neutrino::rect box, std::string_view text, const neutrino::text_params& p) {
            constexpr int pad = 8;
            const neutrino::rect inner{box.x + pad, box.y + pad, box.w - 2 * pad, box.h - 2 * pad};
            const neutrino::dim size = neutrino::measure(text, m_font, p, inner.w);
            neutrino::draw_rect_fill(box, neutrino::color{0, 0, 0, 190});
            neutrino::draw_rect(box, neutrino::color{140, 150, 190});
            const neutrino::rect block{inner.x, inner.y + (inner.h - size.height) / 2, inner.w, size.height};
            neutrino::draw_text(block, text, m_font, p);
        }

        // Sixteen stripes, 40 units wide, blue and grey in turn.
        void draw_busy_backdrop() {
            for (int i = 0; i < 16; ++i) {
                const auto shade = static_cast <std::uint8_t>(60 + (i % 2) * 50);
                neutrino::draw_rect_fill(neutrino::rect{i * 40, 0, 40, screen_h},
                                         neutrino::color{shade, static_cast <std::uint8_t>(shade + 40), 160});
            }
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

The full source is `tutorials/howto/hud_and_text/text_effects.cc`; `neutrino_howto 17` opens it, and Escape goes back to the cards.

**Notes.**

- Each draw is one quad per glyph, so an outline costs nine times the text. For a title that does not change, draw it once into an [on-demand layer](../concepts/drawing/layers.md) or a texture with `compose()`.
- Pass `measure` the same `text_params` as `draw_text`: scale, spacing and tab width change the size.
- `draw_text` in a box draws lines past the box's bottom too; set a [clip](../concepts/drawing/painter.md#the-clip) to cut them off.
- For columns of numbers, a font whose digits are all one width (the BIOS fonts are monospaced) keeps right-aligned numbers in tidy columns.
- Translucent text drawn this way shows its copies through each other. To fade an outlined label, draw it opaque into a layer and fade the layer's `opacity`.

---

## See also

- [Text](../concepts/drawing/text.md): fonts, `draw_text`, `measure`, `wrap` and the rest of the layout calls.
- [Layers](../concepts/drawing/layers.md): order, on-demand layers and `needs_redraw`.
- [The camera](../concepts/drawing/camera.md): `to_render_coords` and world positions.
- [Shapes and lines](../concepts/drawing/shapes-and-lines.md): `fill_polygon`, `arc` and `ellipse`.
- [Panels and menus](./panels-and-menus.md): bevelled panels, framed boxes, dialogs, tooltips and tabs.
- [Drawing tutorial, part 6](../tutorial/drawing/06-layers.md): a HUD redrawn only when what it shows changes.
