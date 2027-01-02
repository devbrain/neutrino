---
title: Panels and menus
description: Recipes for a bevelled panel with buttons that press in, a 9-slice frame from one small picture, a dialog that opens from its middle, dialogue typed out letter by letter, scrolling and staggered credits, a tooltip that stays on screen, and a group box with tabs.
---

# Panels and menus

These recipes draw a game's own interface by hand: panels, frames and buttons are rectangles and lines, their labels are text, and the scene keeps their state in `fixed_update()` and draws it in `render()`. That suits a game's own look and a few controls. For real widgets, such as text fields, sliders, lists and layouts, the engine has a Nuklear UI ([The UI](../concepts/ui.md)), shown in [drawing tutorial part 14](../tutorial/drawing/14-ui-panel.md). Read [The painter](../concepts/drawing/painter.md) and [Text](../concepts/drawing/text.md) first. Each recipe is a whole program, a card of the How-to launcher `neutrino_howto`, and its section says where its source is. Where a program stands in for a game, the code says "the demo": the dialog opens and closes on a timer, and the inventory holds the same items over and over. The pictures show what the programs draw, without a mouse pointer: where a recipe reads the mouse, the test that took its picture moved the pointer, and held or clicked the button.

| Recipe | What you get | Tools |
|---|---|---|
| [Draw a bevelled panel and a button that presses](#draw-a-bevelled-panel-and-a-button-that-presses) | a raised window, a sunken display, buttons that press in, a status bar | `draw_line`, `in.held`, `in.released` |
| [Frame boxes of any size with one small picture](#frame-boxes-of-any-size-with-one-small-picture) | one 24 × 24 frame stretched to any box | `draw_texture` with a `src` rectangle, `insets` |
| [Open a dialog from its middle](#open-a-dialog-from-its-middle) | a dialog that opens and closes in 200 ms, two ways | the clip; a layer's `scale` and `pivot` |
| [Type out dialogue letter by letter](#type-out-dialogue-letter-by-letter) | text that appears at a steady pace with a beat after each sentence | `wrap`, a prefix of the text |
| [Roll the credits](#roll-the-credits) | credits rising through a window and fading at its edges; lines fading in one after another | the clip, text alpha |
| [Show a tooltip that stays on screen](#show-a-tooltip-that-stays-on-screen) | a sign over the hovered slot that goes below it near the top and stays inside the screen | `measure`, `render_size`, `std::clamp` |
| [Draw a group box and tabs](#draw-a-group-box-and-tabs) | an etched frame with its title in a gap; tabs with the chosen one raised | `draw_line`, drawing order |

Every scene here runs on a 640 × 360 screen. Its size, `screen_w` and `screen_h`, the Windows 3.1 colours, `over()` and `draw_bevel()` are in `tutorials/howto/panels_and_menus/panels.hh`, which every recipe includes; the first recipe shows it. The fonts are the built-in VGA font, a member of each scene, and the tooltip's pictures come from the tutorials' sprite sheet, `tutorials/assets/arcade_platformer.png` in the repository, shipped in an `assets` folder beside the program and loaded from `neutrino::program_folder() / "assets"` ([The program's folder](../concepts/game-files.md#the-programs-folder)).

---

## Draw a bevelled panel and a button that presses

![A grey window with a navy title bar, Army orders, on a teal desktop. Inside it a dark green sunken display says Choose an order; below it three buttons, Move, Fight and Rest, with Fight pressed in, the mouse button held on it; at the bottom a status bar with three sunken cells, Turn 12, Gold 340 and Army 4/8.](/img/howto/panels-and-menus/bevel-button.png)

**The problem.** Warlords draws its whole interface in the Windows 3.1 style: raised windows, sunken displays, buttons that press in when clicked. Each of them is a rectangle with a light edge on two sides and a dark edge on the other two.

**The idea.** A bevel is a few lines just inside a rectangle: light along the top and left, dark along the bottom and right, for a surface that stands out; the colours swapped for one sunk in. Two pixels deep reads as a button or a window, one as a status cell.

- A pressed button swaps its bevel's colours and moves its label one pixel right and down, so it looks pushed in. Warlords' bevel painter does the same.
- A button is pressed while the mouse button, pressed on it, is held with the pointer on it. The click is the release over it, so a player who presses and slides off has changed their mind, and a press that began elsewhere, on another button or the desktop, clicks nothing.
- The status bar is a raised strip of sunken cells: the same function, twice.

**The code.** The screen's size, the colours, `over()` and the bevel, in `panels.hh`, which the later recipes include too:

```cpp
// The screen every recipe draws on, in render units.
inline constexpr int screen_w = 640;
inline constexpr int screen_h = 360;

// Windows 3.1's colours.
inline constexpr neutrino::color face{192, 192, 192};
inline constexpr neutrino::color light{255, 255, 255};
inline constexpr neutrino::color shade{128, 128, 128};
inline constexpr neutrino::color black{0, 0, 0};
inline constexpr neutrino::color navy{0, 0, 128};
inline constexpr neutrino::color desktop{0, 128, 128};

// Whether the pointer at `p` is over `r`.
[[nodiscard]] inline bool over(neutrino::rect r, neutrino::render_pos p) {
    return p.x >= r.x && p.x < r.x + r.w && p.y >= r.y && p.y < r.y + r.h;
}

// `depth` pixels of bevel inside `r`: `top_left` along the top and left edges,
// `bottom_right` along the bottom and right. Raised: light, then dark; sunken: swapped.
inline void draw_bevel(neutrino::rect r, int depth, neutrino::color top_left, neutrino::color bottom_right) {
    for (int i = 0; i < depth; ++i) {
        const int x0 = r.x + i;
        const int y0 = r.y + i;
        const int x1 = r.x + r.w - 1 - i;
        const int y1 = r.y + r.h - 1 - i;
        neutrino::draw_line(x0, y0, x1 - 1, y0, top_left);       // top
        neutrino::draw_line(x0, y0, x0, y1 - 1, top_left);       // left
        neutrino::draw_line(x0, y1, x1, y1, bottom_right);       // bottom
        neutrino::draw_line(x1, y0, x1, y1, bottom_right);       // right
    }
}
```

The button and the scene, in `bevel_button.cc`:

```cpp
struct button {
    neutrino::rect area;
    std::string_view label;
    bool pressed = false;   // pressed on, and held down with the pointer on it
};

class bevel_button_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            const neutrino::render_pos p = in.pointer().render;
            // A press picks the button under the pointer, and only that one presses in. A click
            // is its release over it: sliding off before letting go cancels it, and a press
            // that began elsewhere clicks nothing.
            if (in.pressed(neutrino::mouse_button::left)) {
                m_armed = button_at(p);
            }
            for (std::size_t i = 0; i < m_buttons.size(); ++i) {
                button& b = m_buttons[i];
                const bool mine = m_armed == i && over(b.area, p);
                b.pressed = mine && in.held(neutrino::mouse_button::left);
                if (mine && in.released(neutrino::mouse_button::left)) {
                    m_message = std::string(b.label) + " ordered";
                }
            }
            if (in.released(neutrino::mouse_button::left)) {
                m_armed.reset();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, desktop);

            // A raised window: a black frame, a bevel inside it, a title bar.
            const neutrino::rect window{120, 50, 400, 240};
            neutrino::draw_rect_fill(window, face);
            neutrino::draw_rect(window, black);
            draw_bevel(neutrino::rect{window.x + 1, window.y + 1, window.w - 2, window.h - 2}, 2, light, shade);
            neutrino::draw_rect_fill(neutrino::rect{window.x + 4, window.y + 4, window.w - 8, 20}, navy);
            neutrino::draw_text(neutrino::point{window.x + window.w / 2, window.y + 6}, "Army orders", m_font,
                                {.align = neutrino::text_align::center});

            // A sunken display: the same bevel, colours swapped.
            const neutrino::rect display{window.x + 16, window.y + 40, window.w - 32, 110};
            neutrino::draw_rect_fill(display, neutrino::color{20, 40, 30});
            draw_bevel(display, 2, shade, light);
            neutrino::draw_text(neutrino::point{display.x + 12, display.y + 12}, m_message, m_font,
                                {.color = neutrino::color{120, 255, 140}});

            for (const button& b : m_buttons) {
                draw_button(b);
            }

            // A status bar: a raised strip of sunken cells.
            const neutrino::rect bar{window.x + 4, window.y + window.h - 30, window.w - 8, 26};
            draw_bevel(bar, 1, light, shade);
            const std::array <std::string_view, 3> cells{"Turn 12", "Gold 340", "Army 4/8"};
            for (std::size_t i = 0; i < cells.size(); ++i) {
                const neutrino::rect cell{bar.x + 4 + static_cast <int>(i) * 130, bar.y + 3, 124, bar.h - 6};
                draw_bevel(cell, 1, shade, light);
                neutrino::draw_text(neutrino::point{cell.x + 6, cell.y + 2}, cells[i], m_font, {.color = black});
            }
        }

    private:
        [[nodiscard]] std::optional <std::size_t> button_at(neutrino::render_pos p) const {
            for (std::size_t i = 0; i < m_buttons.size(); ++i) {
                if (over(m_buttons[i].area, p)) {
                    return i;
                }
            }
            return std::nullopt;
        }

        // Pressed, the bevel's colours swap and the label moves a pixel right and down.
        void draw_button(const button& b) {
            neutrino::draw_rect_fill(b.area, face);
            neutrino::draw_rect(b.area, black);
            const neutrino::rect in{b.area.x + 1, b.area.y + 1, b.area.w - 2, b.area.h - 2};
            if (b.pressed) {
                draw_bevel(in, 2, shade, light);
            } else {
                draw_bevel(in, 2, light, shade);
            }
            const int push = b.pressed ? 1 : 0;
            const neutrino::point at{b.area.x + b.area.w / 2 + push, b.area.y + (b.area.h - 16) / 2 + push};
            neutrino::draw_text(at, b.label, m_font, {.color = black, .align = neutrino::text_align::center});
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        std::array <button, 3> m_buttons{{{{152, 212, 100, 30}, "Move"},
                                          {{270, 212, 100, 30}, "Fight"},
                                          {{388, 212, 100, 30}, "Rest"}}};
        std::optional <std::size_t> m_armed;   // the button the held press began on
        std::string m_message = "Choose an order";
};
```

The full source is `tutorials/howto/panels_and_menus/bevel_button.cc`, with `panels.hh`; `neutrino_howto 21` opens it, and Escape goes back to the cards.

**Notes.**

- The light lines stop a pixel short, so the dark ones own the bottom-left and top-right corners, as Windows 3.1 draws them.
- `fixed_update()` changes the buttons and the message; `render()` only reads them. The pointer arrives in render units, the units the buttons are drawn in.
- A button that acts at once, such as fire, tests `in.pressed`; a menu button acts on release.
- A button under the pointer can light up too: test `over()` without the mouse button and draw a lighter face.

---

## Frame boxes of any size with one small picture

![On the left a 24 by 24 frame picture shown six times its size, a gold rim with a rivet in each corner round a dark middle, crossed by dashed lines a third of the way in. On the right the same frame on boxes of many sizes: a HUD box reading LEVEL 7 GEMS x12, a wide box of wrapped text, a tall narrow box and two flat ones.](/img/howto/panels-and-menus/nine-slice.png)

**The problem.** brix frames its HUD panel with a box made of border tiles. A game needs such frames in many sizes: a score box, a text box, a bar. Stretching one picture would stretch its corners and its rim too.

**The idea.** Cut the picture into nine parts along two lines across and two down, `border` pixels from each edge: a *9-slice*. Draw the corners at their size, the top and bottom edges stretched along, the left and right edges stretched down, and the middle stretched both ways. `draw_texture(t, dst, {.src = src})` draws part `src` of a texture into the rectangle `dst`, so each part is one call.

- `scale` multiplies the corners and the border, so a pixel-art frame keeps its chunky look at twice its size.
- The picture is drawn with the painter into a 24 × 24 target texture once, in `on_enter()`. `compose()` draws into it, and `on_lost()` draws it again if the GPU loses it ([Pictures and textures](../concepts/drawing/pictures-and-textures.md)).
- A picture from a file works the same: `neutrino::texture::from_image(neutrino::load_image(path), [path] { return neutrino::load_image(path); })`. The producer loads it again if the GPU loses it; without one, a device reset ends the application, unless it runs with `texture_loss_policy::cpu_images`, which keeps a copy of the picture.

**The code.**

```cpp
// The frame's picture, 24 x 24: a rim with a rivet in each corner round a dark middle.
void paint_frame_picture() {
    neutrino::draw_rect_fill(neutrino::rect{0, 0, 24, 24}, neutrino::color{24, 28, 52});
    neutrino::draw_rect(neutrino::rect{0, 0, 24, 24}, neutrino::color{10, 10, 16});
    neutrino::draw_rect(neutrino::rect{1, 1, 22, 22}, neutrino::color{240, 190, 80});
    neutrino::draw_rect(neutrino::rect{2, 2, 20, 20}, neutrino::color{170, 110, 40});
    neutrino::draw_rect(neutrino::rect{3, 3, 18, 18}, neutrino::color{10, 10, 16});
    for (const neutrino::point c : {neutrino::point{4, 4}, neutrino::point{18, 4}, neutrino::point{4, 18},
                                    neutrino::point{18, 18}}) {
        neutrino::draw_rect_fill(neutrino::rect{c.x, c.y, 2, 2}, neutrino::color{240, 190, 80});
    }
}

// `t` drawn onto `dst` in nine parts: the corners at their size (times `scale`), the
// edges stretched along, the middle both ways. `border` is how far in the corners reach.
void draw_nine_slice(const neutrino::texture& t, neutrino::insets border, neutrino::rect dst, int scale = 1) {
    const neutrino::dim s = t.size();
    const std::array <int, 4> sx{0, border.left, s.width - border.right, s.width};
    const std::array <int, 4> sy{0, border.top, s.height - border.bottom, s.height};
    const std::array <int, 4> dx{dst.x, dst.x + border.left * scale, dst.x + dst.w - border.right * scale,
                                 dst.x + dst.w};
    const std::array <int, 4> dy{dst.y, dst.y + border.top * scale, dst.y + dst.h - border.bottom * scale,
                                 dst.y + dst.h};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t col = 0; col < 3; ++col) {
            const neutrino::rect src{sx[col], sy[row], sx[col + 1] - sx[col], sy[row + 1] - sy[row]};
            const neutrino::rect to{dx[col], dy[row], dx[col + 1] - dx[col], dy[row + 1] - dy[row]};
            if (src.w > 0 && src.h > 0 && to.w > 0 && to.h > 0) {
                neutrino::draw_texture(t, to, {.src = src});
            }
        }
    }
}

class nine_slice_scene final : public neutrino::base_scene {
    public:
        void on_enter() override {
            m_frame = neutrino::texture::create(neutrino::dim{24, 24}, neutrino::texture_access::target);
            if (m_frame) {
                m_frame->compose([] { paint_frame_picture(); });
                m_frame->on_lost([](neutrino::texture& t) { t.compose([] { paint_frame_picture(); }); });
            }
        }

        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{60, 90, 130});
            if (!m_frame) {
                return;
            }
            const neutrino::insets border{8, 8, 8, 8};

            // The picture itself, six times its size, with the lines it is cut along.
            const neutrino::rect big{24, 40, 144, 144};
            neutrino::draw_texture(*m_frame, big);
            for (const int at : {48, 96}) {
                neutrino::draw_line_dashed(neutrino::point{big.x + at, big.y - 6},
                                           neutrino::point{big.x + at, big.y + big.h + 5}, 4, 3,
                                           neutrino::colors::white);
                neutrino::draw_line_dashed(neutrino::point{big.x - 6, big.y + at},
                                           neutrino::point{big.x + big.w + 5, big.y + at}, 4, 3,
                                           neutrino::colors::white);
            }
            neutrino::draw_text(neutrino::point{big.x + big.w / 2, big.y + big.h + 12}, "24 x 24", m_font,
                                {.align = neutrino::text_align::center});

            // A HUD box sized to its text.
            const std::string_view hud = "LEVEL 7   GEMS x12";
            const neutrino::dim size = neutrino::measure(hud, m_font);
            const neutrino::rect box{212, 24, size.width + 40, size.height + 28};
            draw_nine_slice(*m_frame, border, box, 2);
            neutrino::draw_text(neutrino::point{box.x + 20, box.y + 14}, hud, m_font,
                                {.color = neutrino::color{250, 214, 120}});

            // A wide box with wrapped text, a tall one, two flat ones.
            const neutrino::rect text_box{212, 96, 404, 104};
            draw_nine_slice(*m_frame, border, text_box, 2);
            neutrino::draw_text(neutrino::rect{text_box.x + 20, text_box.y + 18, text_box.w - 40, text_box.h - 36},
                                "One small picture, any size: the corners keep their size, the edges stretch "
                                "along, the middle stretches both ways.", m_font);
            draw_nine_slice(*m_frame, border, neutrino::rect{212, 216, 56, 120}, 2);
            draw_nine_slice(*m_frame, border, neutrino::rect{284, 216, 332, 40}, 2);
            draw_nine_slice(*m_frame, border, neutrino::rect{284, 272, 332, 64}, 1);
        }

    private:
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        std::optional <neutrino::texture> m_frame;
};
```

The full source is `tutorials/howto/panels_and_menus/nine_slice.cc`; `neutrino_howto 22` opens it, and Escape goes back to the cards.

**Notes.**

- Stretched edges suit plain rims. A patterned edge, such as a rope or a chain, should be repeated along instead: draw its part again and again, a part's length at a time.
- **A frame on a sprite sheet.** `quad_params::crop` trims a picture but keeps the rest where it was, so it cannot stretch a part. Draw the picture through `draw_geometry(vertices, indices, address)` instead: uv 0..1 spans the picture wherever its atlas put it, so the nine parts are a 4 × 4 grid of corners — uv 0, `border / width`, `1 - border / width` and 1 across, likewise down — and 54 indices, two triangles per part. Or cut it into nine pictures with `slice_image` and draw each with `draw_picture(rect, address)`, which stretches a picture into a rectangle.
- A box smaller than its two borders makes the corners overlap. Keep boxes at least `2 * border * scale` each way.
- Nine quads from one texture is cheap: draw as many framed boxes as you like.

---

## Open a dialog from its middle

![Two dialogs half open over a green checkerboard. The left one is cut to a band round its middle: its text shows at full size, its title and OK button are hidden. The right one is squashed to half its height: its title SCALE, its text and its OK button are all there, flattened.](/img/howto/panels-and-menus/dialog-open.png)

**The problem.** brix opens its dialogs from the middle: a band across the dialog's middle grows up and down to its full height in 200 ms. Closing can run the same in reverse.

**The idea.** One value, `m_open`, goes from 0 to 1 in 0.2 s in `fixed_update()`, towards what the game wants. Two ways show it:

- **The clip** (left). Draw the dialog at full size with the [clip](../concepts/drawing/painter.md#the-clip) set to a band `m_open` of its height round its middle. Nothing moves or squashes: the dialog is uncovered. This is brix's way.
- **A layer's scale** (right). Draw the dialog once into an on-demand layer of its own, and squash the layer about the dialog's middle with `style_of(id).scale = layer_scale{1, m_open}` and `pivot`. The compositor squashes the finished picture, so the dialog grows out of a line.

The clip needs no layer, and each panel can have its own clip, so it suits a menu of several panels opening one after another. The scale draws the dialog once and only changes its style, and it combines with the rest of the style: an `opacity` fade, an `offset` to slide in. It costs a layer for each panel that animates.

**The code.**

```cpp
void draw_dialog(neutrino::rect r, neutrino::font_id font, std::string_view title) {
    neutrino::draw_rect_fill(r, neutrino::color{28, 30, 54});
    neutrino::draw_rect(r, neutrino::color{240, 190, 80});
    neutrino::draw_rect(neutrino::rect{r.x + 2, r.y + 2, r.w - 4, r.h - 4}, neutrino::color{170, 110, 40});
    neutrino::draw_text(neutrino::point{r.x + r.w / 2, r.y + 14}, title, font,
                        {.color = neutrino::color{250, 214, 120}, .align = neutrino::text_align::center,
                         .scale = 2.0f});
    neutrino::draw_text(neutrino::rect{r.x + 20, r.y + 56, r.w - 40, 80},
                        "Quit to the main menu? Your progress since the last save is lost.", font);
    const neutrino::rect ok{r.x + r.w / 2 - 40, r.y + r.h - 44, 80, 28};
    neutrino::draw_rect_fill(ok, neutrino::color{170, 110, 40});
    neutrino::draw_text(neutrino::point{ok.x + ok.w / 2, ok.y + 6}, "OK", font,
                        {.align = neutrino::text_align::center});
}

class dialog_open_scene final : public neutrino::base_scene {
    public:
        static constexpr float open_seconds = 0.2f;

        void open() { m_wanted = 1.0f; }
        void close() { m_wanted = 0.0f; }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            // The demo: open at 0.5 s, close 2 s later, and again.
            m_time += dt.count();
            if (std::fmod(m_time, 4.0f) >= 0.5f && std::fmod(m_time, 4.0f) < 2.5f) {
                open();
            } else {
                close();
            }

            const float step = dt.count() / open_seconds;
            m_open = m_wanted > m_open ? std::min(m_wanted, m_open + step) : std::max(m_wanted, m_open - step);

            // The layer way: the dialog's layer squashed about the dialog's middle.
            neutrino::layer_style& s = style_of(m_dialog);
            s.scale = neutrino::layer_scale{1.0f, m_open};
            s.pivot = neutrino::render_delta{right_box.x + right_box.w / 2.0f, right_box.y + right_box.h / 2.0f};
        }

        void render() override {
            draw_backdrop();
            draw_dialog_clipped(left_box, m_open);

            // The layer way: the dialog is drawn once and kept; only its style changes.
            if (neutrino::needs_redraw(m_dialog)) {
                WITH_LAYER(m_dialog) {
                    draw_dialog(right_box, m_font, "SCALE");
                }
            }
        }

    private:
        static constexpr neutrino::rect left_box{30, 80, 280, 200};
        static constexpr neutrino::rect right_box{330, 80, 280, 200};

        // The clip way: only a band in the middle of the dialog is drawn, `open` of its height.
        void draw_dialog_clipped(neutrino::rect r, float open) {
            const int h = static_cast <int>(std::lround(static_cast <float>(r.h) * open));
            if (h <= 0) {
                return;
            }
            neutrino::painter_state s = neutrino::get_painter_state();
            s.clip = neutrino::rect{r.x, r.y + (r.h - h) / 2, r.w, h};
            WITH_STATE(s) {
                draw_dialog(r, m_font, "CLIP");
            }
        }

        void draw_backdrop() {
            for (int y = 0; y < screen_h; y += 20) {
                for (int x = 0; x < screen_w; x += 20) {
                    const bool dark = ((x + y) / 20) % 2 == 0;
                    neutrino::draw_rect_fill(neutrino::rect{x, y, 20, 20},
                                             dark ? neutrino::color{50, 80, 60} : neutrino::color{60, 96, 70});
                }
            }
        }

        // Declared squashed flat: a frame drawn before the first fixed_update() shows it closed.
        neutrino::layer_id m_dialog = declare_layer({.redraw = neutrino::redraw_mode::on_demand,
                                                     .style = {.scale = neutrino::layer_scale{1.0f, 0.0f}}});
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_open = 0.0f;     // 0 closed, 1 open
        float m_wanted = 0.0f;
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/panels_and_menus/dialog_open.cc`; `neutrino_howto 23` opens it, and Escape goes back to the cards.

**Notes.**

- `pivot` is measured from the top-left of the rectangle the layer is drawn onto, the screen here. Unset, it is that rectangle's centre: right for a dialog centred on the screen.
- When the dialog's content changes, such as a button lighting up, `clear()` its layer and draw it again. An on-demand layer is drawn only when `needs_redraw` says it lost its picture, or when you choose.
- Ignore clicks until the dialog is fully open. The scale changes only how the layer looks; the buttons are where they are drawn, which matches the picture only at scale 1.
- A scale of 0 hides a layer, so the closed dialog shows nothing while its layer keeps its picture for the next opening.
- The layer is declared with the closed style, `layer_scale{1.0f, 0.0f}`: a frame drawn before the first `fixed_update()` would otherwise show the dialog open.

---

## Type out dialogue letter by letter

![Green hills under a blue sky; at the bottom a dark speech box with a red name tag, OLD MAN, whose text has been typed up to the middle of the second line, ending in the middle of a word.](/img/howto/panels-and-menus/typewriter.png)

**The problem.** In a role-playing game's dialogue box, the text appears a letter at a time, pauses after each sentence, and a key shows the rest at once. Typed into a box that wraps as it goes, a long word at the end of a line starts on the first line and jumps to the next when it no longer fits.

**The idea.** Wrap the whole text once, when it is said, with `wrap(text, font, width, params)`, and join its lines with `'\n'` into a page. Each frame, draw the first `m_shown` bytes of the page at a point. The lines break where the whole text breaks, so no word jumps.

- An accumulator in `fixed_update()` shows one more character every 0.03 s. After `.`, `!` or `?` it sends its clock below zero, which adds a 0.3 s beat.
- `next_char` steps over a whole UTF-8 character, so the shown part never ends inside one.
- When all is shown, a small arrow blinks, and Space goes on to the next page of what is said.

**The code.**

```cpp
// What the old man says, a page at a time.
constexpr std::array <std::string_view, 3> speech{
    "The road north is not safe after dark! Take this lantern. The cave past the river "
    "holds the first of the three keys; bring all three to the old tower.",
    "The second key lies under the ice of the mountain lake. Cross before the thaw, and do "
    "not trust the ferryman.",
    "Nobody has seen the third key in a hundred years. Some say the tower keeps it itself."};

// The index after the character at `i`; UTF-8 continuation bytes are 10xxxxxx.
[[nodiscard]] std::size_t next_char(std::string_view s, std::size_t i) {
    ++i;
    while (i < s.size() && (static_cast <unsigned char>(s[i]) & 0xC0) == 0x80) {
        ++i;
    }
    return i;
}

class typewriter_scene final : public neutrino::base_scene {
    public:
        typewriter_scene() {
            say(speech[m_said]);
        }

        // Breaks the whole text into lines once, so a word never jumps to the next line while
        // it is typed; the page holds the lines joined by '\n'.
        void say(std::string_view text) {
            m_page.clear();
            for (const neutrino::line_range& l : neutrino::wrap(text, m_font, text_area.w, m_params)) {
                if (!m_page.empty()) {
                    m_page += '\n';
                }
                m_page.append(text.substr(l.begin, l.end - l.begin));
            }
            m_shown = 0;
            m_clock = 0.0f;
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
            if (in.pressed(neutrino::key::space)) {
                if (m_shown < m_page.size()) {
                    m_shown = m_page.size();   // the player hurries it
                } else {
                    m_said = (m_said + 1) % speech.size();   // the player goes on
                    say(speech[m_said]);
                }
            }
            m_clock += dt.count();
            while (m_shown < m_page.size() && m_clock >= seconds_per_char) {
                m_clock -= seconds_per_char;
                const char c = m_page[m_shown];
                m_shown = next_char(m_page, m_shown);
                if (c == '.' || c == '!' || c == '?') {
                    m_clock -= 0.3f;   // a beat after a sentence
                }
            }
        }

        void render() override {
            draw_backdrop();

            const neutrino::rect box{text_area.x - 16, text_area.y - 14, text_area.w + 32, 104};
            neutrino::draw_rect_fill(box, neutrino::color{10, 12, 30, 230});
            neutrino::draw_rect(box, neutrino::colors::white);
            neutrino::draw_rect_fill(neutrino::rect{box.x + 12, box.y - 12, 96, 22}, neutrino::color{170, 40, 50});
            neutrino::draw_text(neutrino::point{box.x + 60, box.y - 9}, "OLD MAN", m_font,
                                {.align = neutrino::text_align::center});

            neutrino::draw_text(neutrino::point{text_area.x, text_area.y},
                                std::string_view(m_page).substr(0, m_shown), m_font, m_params);

            // All shown: a blinking arrow asks for the next page.
            if (m_shown == m_page.size() && std::fmod(m_time, 0.6f) < 0.4f) {
                const float x = static_cast <float>(box.x + box.w - 24);
                const float y = static_cast <float>(box.y + box.h - 18);
                const std::array <neutrino::render_pos, 3> arrow{{{x, y}, {x + 12, y}, {x + 6, y + 8}}};
                neutrino::fill_polygon(arrow, neutrino::colors::white);
            }
        }

    private:
        void draw_backdrop() {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{70, 110, 170});
            neutrino::draw_rect_fill(neutrino::rect{0, 280, screen_w, screen_h - 280},
                                     neutrino::color{60, 110, 60});
            neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{150.0f, 250.0f}, 260.0f, 110.0f),
                                   neutrino::color{70, 130, 70});
            neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{520.0f, 270.0f}, 280.0f, 100.0f),
                                   neutrino::color{60, 110, 60});
        }

        static constexpr float seconds_per_char = 0.03f;
        static constexpr neutrino::rect text_area{56, 238, 528, 80};

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        neutrino::text_params m_params{.line_spacing = 6};
        std::string m_page;
        std::size_t m_shown = 0;   // bytes of m_page shown
        std::size_t m_said = 0;    // which of the speech's pages m_page holds
        float m_clock = 0.0f;
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/panels_and_menus/typewriter.cc`; `neutrino_howto 24` opens it, and Escape goes back to the cards.

**Notes.**

- Draw the prefix at a `point`, not in a `rect`: in a rect, `draw_text` wraps again, and a half-typed text wraps differently from the whole one.
- `wrap` gives each line as a byte range without the space it broke at, so `'\n'` takes the space's place.
- For text longer than the box, split the lines into pages of as many lines as fit, and show one page at a time.
- A short sound every two or three characters, not every one, makes the typing heard without a buzz.

---

## Roll the credits

![Two dark windows of credits. In the left one the lines are rising: DESIGN at the top half faded, TESTING at the bottom just appearing. In the right one the lines stand still: DESIGN gone, Mira Holt almost gone, Tomas Brandt fading and the rest bright.](/img/howto/panels-and-menus/credits.png)

**The problem.** End credits rise through a window, and lines should not pop in and out at its edges. Warlords' intro shows its credits standing still instead: each line fades in a little after the one above, and they fade out in the same order.

**The idea.** Both fade each line through the alpha of its text colour.

- **Scrolling** (left). Draw every line from the window's bottom minus the scroll, with the clip set to the window. A line's alpha is how far its middle is from the nearer edge, over a fade zone of 32 pixels: 0 at the edge, 1 farther in. The clip cuts what crosses the edge, and lines outside the window are skipped.
- **Staggered** (right). Line `i` starts at `i × 0.25` s and fades in over 0.5 s; 3 s after its start it fades out, over 0.5 s. So it is fully bright for 2.5 s and seen for 3.5 s. Its alpha is the smaller of the fade-in and the fade-out, clamped to 0..1.

**The code.**

```cpp
struct credit {
    std::string_view text;
    bool heading;
};

constexpr std::array <credit, 14> credits{{
    {"DESIGN", true}, {"Mira Holt", false}, {"Tomas Brandt", false},
    {"PROGRAMMING", true}, {"Lena Ott", false}, {"Ravi Sen", false}, {"June Park", false},
    {"ART", true}, {"Otto Weil", false},
    {"MUSIC", true}, {"Clara Voss", false},
    {"TESTING", true}, {"Everyone", false}, {"Thank you for playing", false},
}};

class credits_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
            m_scroll += 24.0f * dt.count();   // render pixels a second
            if (m_scroll > static_cast <float>(scroll_window.h + credits_height())) {
                m_scroll = 0.0f;   // round again
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{12, 10, 24});
            draw_scrolling(scroll_window, m_scroll);
            draw_staggered(stagger_window, std::fmod(m_time, 8.0f));
        }

    private:
        static constexpr neutrino::rect scroll_window{40, 40, 260, 280};
        static constexpr neutrino::rect stagger_window{340, 40, 260, 280};
        static constexpr float fade_zone = 32.0f;   // render pixels at each edge

        [[nodiscard]] static int line_height(const credit& c) { return c.heading ? 30 : 20; }

        [[nodiscard]] static int credits_height() {
            int h = 0;
            for (const credit& c : credits) {
                h += line_height(c);
            }
            return h;
        }

        void draw_line_of(const credit& c, neutrino::point at, float alpha) {
            neutrino::color colour = c.heading ? neutrino::color{240, 190, 80} : neutrino::colors::white;
            colour.a = static_cast <std::uint8_t>(255.0f * std::clamp(alpha, 0.0f, 1.0f));
            neutrino::draw_text(at, c.text, m_font, {.color = colour, .align = neutrino::text_align::center});
        }

        // The lines rise through the window, cut off at its edges by the clip; each fades
        // as its middle nears an edge.
        void draw_scrolling(neutrino::rect window, float scroll) {
            neutrino::draw_rect(window, neutrino::color{60, 60, 90});
            const float top = static_cast <float>(window.y);
            const float bottom = static_cast <float>(window.y + window.h);
            neutrino::painter_state s = neutrino::get_painter_state();
            s.clip = window;
            WITH_STATE(s) {
                float y = bottom - scroll;
                for (const credit& c : credits) {
                    const float text_y = y + (c.heading ? 10.0f : 0.0f);
                    if (text_y + 16.0f > top && text_y < bottom) {                 // only what shows
                        const float middle = text_y + 8.0f;
                        const float edge = std::min(middle - top, bottom - middle);
                        draw_line_of(c, neutrino::point{window.x + window.w / 2, static_cast <int>(text_y)},
                                     edge / fade_zone);
                    }
                    y += static_cast <float>(line_height(c));
                }
            }
        }

        // Warlords' intro: the lines stand still and come in one after another, then go.
        void draw_staggered(neutrino::rect window, float t) {
            neutrino::draw_rect(window, neutrino::color{60, 60, 90});
            constexpr float stagger = 0.25f;   // between two lines
            constexpr float fade = 0.5f;
            constexpr float stay = 3.0f;
            int y = window.y + 12;
            for (std::size_t i = 0; i < credits.size(); ++i) {
                const float start = static_cast <float>(i) * stagger;
                const float in = (t - start) / fade;
                const float out = (t - start - stay) / fade;
                draw_line_of(credits[i], neutrino::point{window.x + window.w / 2, y + (credits[i].heading ? 4 : 0)},
                             std::min(in, 1.0f - out));
                y += credits[i].heading ? 22 : 16;
            }
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        float m_scroll = 0.0f;
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/panels_and_menus/credits.cc`; `neutrino_howto 25` opens it, and Escape goes back to the cards.

**Notes.**

- `draw_text` puts text on whole pixels: at 24 pixels a second a line moves one pixel every few frames, which reads as smooth for text this size.
- To stop at the end instead of going round again, clamp `m_scroll` at the credits' height plus half the window's: the last line then stops near the window's middle, clear of the fade.
- A line's alpha multiplies its glyphs, so a faded line over a picture shows the picture through it.
- With more credits than fit, the staggered way shows them a screenful at a time: start the next group when the last one has gone.

---

## Show a tooltip that stays on screen

![An inventory of four rows of slots holding coins, radishes, berries, bombs and arrows. The top-right slot, where the pointer rests, is lit and holds a radish; a wooden sign reading Radish, Restores 5 health hangs below the slot, pushed left to stay inside the screen, its tip still pointing up at the radish.](/img/howto/panels-and-menus/tooltip.png)

**The problem.** Warlords shows a wooden signpost above the tile it describes; near the top of the map it goes below the tile, and it never leaves the map. An inventory's tooltip needs the same: above the slot, unless there is no room, and never off the screen.

**The idea.** `measure` the text and size the sign to fit. Place it centred above the target; if its top would be above the margin, put it below. Then clamp `x` into the screen. The tip's `x` is clamped into the sign, so the tip stays on the sign and points at the target as far as it can.

- The tip shows after the pointer has rested on one slot for half a second; another slot starts the wait again. A tooltip that shows at once flickers as the pointer crosses the inventory.
- `measure` of text with `'\n'` gives the widest line and the height of all lines.
- `render_size()` is the screen in render units, so the clamp holds whatever the window's size.

**The code.**

```cpp
struct item {
    neutrino::rect cell;   // where its picture is on the sheet
    std::string_view name;
    std::string_view about;
};

constexpr std::array <item, 5> items{{
    {{64, 112, 16, 16}, "Gold coin", "Worth 10 gold.\nSpend it in town."},
    {{96, 32, 16, 16}, "Radish", "Restores 5 health."},
    {{144, 64, 16, 16}, "Wild berry", "Tastes of summer.\nRestores 2 health."},
    {{80, 64, 16, 16}, "Bomb", "Opens cracked walls.\nKeep away from fire."},
    {{64, 64, 16, 16}, "Arrow", "Ammunition for the bow."},
}};

[[nodiscard]] neutrino::image_atlas item_pictures() {
    const neutrino::image sheet =
        neutrino::load_image(neutrino::program_folder() / "assets" / "arcade_platformer.png");
    std::array <neutrino::rect, items.size()> cells;
    for (std::size_t i = 0; i < items.size(); ++i) {
        cells[i] = items[i].cell;
    }
    return neutrino::build_atlas(neutrino::slice_image(sheet, cells));
}

[[nodiscard]] neutrino::atlas load_items() {
    return neutrino::atlas::create(item_pictures(), neutrino::atlas_texture_format::automatic,
                                   neutrino::texture_filter::nearest, item_pictures);
}

class tooltip_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            std::optional <std::size_t> under;
            for (std::size_t i = 0; i < slot_count; ++i) {
                if (over(slot(i), in.pointer().render)) {
                    under = i;
                }
            }
            // The tip waits until the pointer has rested on one slot for a moment.
            m_hover_time = under == m_hovered ? m_hover_time + dt.count() : 0.0f;
            m_hovered = under;
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{40, 34, 30});
            for (std::size_t i = 0; i < slot_count; ++i) {
                const neutrino::rect r = slot(i);
                const bool lit = m_hovered == i;
                neutrino::draw_rect_fill(r, lit ? neutrino::color{90, 76, 60} : neutrino::color{64, 54, 44});
                neutrino::draw_rect(r, neutrino::color{20, 16, 12});
                if (const auto what = item_in(i)) {
                    neutrino::draw_picture(neutrino::rect{r.x + 8, r.y + 8, r.w - 16, r.h - 16},
                                           m_pictures.address(*what));
                }
            }
            if (m_hovered && m_hover_time >= 0.5f) {
                if (const auto what = item_in(*m_hovered)) {
                    draw_tooltip(slot(*m_hovered), items[*what]);
                }
            }
        }

    private:
        static constexpr std::size_t columns = 9;
        static constexpr std::size_t slot_count = 36;

        [[nodiscard]] static neutrino::rect slot(std::size_t i) {
            return {14 + static_cast <int>(i % columns) * 70, 8 + static_cast <int>(i / columns) * 70, 60, 60};
        }

        // The demo's inventory: the five items and two empty slots, over and over.
        [[nodiscard]] static std::optional <std::size_t> item_in(std::size_t slot) {
            const std::size_t what = slot % 7;
            return what < items.size() ? std::optional <std::size_t>{what} : std::nullopt;
        }

        // Centred above `target`; below it if there is no room above; moved sideways to stay
        // on screen. The tip stays over the target.
        void draw_tooltip(neutrino::rect target, const item& it) {
            constexpr int margin = 4;
            constexpr int gap = 10;   // between the target and the box: room for the tip
            const neutrino::dim screen = neutrino::render_size();
            const neutrino::dim name = neutrino::measure(it.name, m_font);
            const neutrino::dim about = neutrino::measure(it.about, m_font);
            const int w = std::max(name.width, about.width) + 20;
            const int h = name.height + about.height + 22;

            const int centre_x = target.x + target.w / 2;
            int y = target.y - gap - h;
            const bool below = y < margin;
            if (below) {
                y = target.y + target.h + gap;
            }
            const int x = std::clamp(centre_x - w / 2, margin, screen.width - margin - w);
            const neutrino::rect box{x, y, w, h};

            // A wooden sign: planks, a bevel, a tip pointing at the target.
            const neutrino::color wood{168, 112, 60};
            const float tip_x = static_cast <float>(std::clamp(centre_x, x + 12, x + w - 12));
            const float base_y = static_cast <float>(below ? box.y : box.y + box.h);
            const float tip_y = base_y + (below ? -static_cast <float>(gap) : static_cast <float>(gap));
            const std::array <neutrino::render_pos, 3> tip{{{tip_x - 8.0f, base_y}, {tip_x + 8.0f, base_y},
                                                            {tip_x, tip_y}}};
            neutrino::fill_polygon(tip, wood * 0.7f);
            neutrino::draw_rect_fill(box, wood);
            for (int py = box.y + 10; py < box.y + box.h; py += 10) {
                neutrino::draw_line(box.x + 2, py, box.x + box.w - 3, py, wood * 0.85f);
            }
            neutrino::draw_rect(box, neutrino::color{40, 24, 10});
            draw_bevel(neutrino::rect{box.x + 1, box.y + 1, box.w - 2, box.h - 2}, 1, wood * 1.3f, wood * 0.6f);
            neutrino::draw_text(neutrino::point{box.x + 10, box.y + 8}, it.name, m_font,
                                {.color = neutrino::color{255, 236, 170}});
            neutrino::draw_text(neutrino::point{box.x + 10, box.y + 14 + name.height}, it.about, m_font,
                                {.color = neutrino::color{40, 24, 10}});
        }

        neutrino::atlas m_pictures = load_items();
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        std::optional <std::size_t> m_hovered;
        float m_hover_time = 0.0f;   // seconds on m_hovered
};
```

The full source is `tutorials/howto/panels_and_menus/tooltip.cc`; `neutrino_howto 26` opens it, and Escape goes back to the cards.

**Notes.**

- Above, then below, then clamped: the same steps place any popup, such as a context menu at the pointer or a speech bubble over a character. [HUD and text](./hud-and-text.md) clamps a name plate the same way.
- Draw the tooltip last, so it lies over everything. In a scene with layers, draw it on the top one.
- `wood * 1.3f` brightens a colour and `wood * 0.6f` darkens it, saturating at 255; alpha is left alone.
- Hovering is in `fixed_update()`, with the pointer of the input snapshot; `render()` only reads the result.

---

## Draw a group box and tabs

![A grey window with three tabs, Army, City and Spells; City is chosen, taller than the others and joined to the page below it. On the page two etched frames, Production and Defence, each with its title in a gap of its top edge and a short table inside.](/img/howto/panels-and-menus/group-box-tabs.png)

**The problem.** Warlords' dialogs gather related settings in etched frames, each titled in a gap of its top edge, and switch pages with tabs, the chosen tab raised and joined to its page.

**The idea.** An etched line is a dark line with a light one a pixel down and right of it, so it looks cut into the panel.

- **Group box.** Draw the frame's top edge in two parts, ending before the title and starting after it, and put the title over the edge's line, half above it. The gap is made of no drawing at all, so it works over any background.
- **Tabs.** Draw in three passes: the tabs not chosen, then the page's bevel, then the chosen tab. Drawn last, two pixels larger to the sides and below and three above, the chosen tab covers the page's top edge beneath it, and so joins the page.

**The code.**

```cpp
struct tab_page {
    std::string_view tab;
    std::string_view left_title;
    std::string_view left_text;
    std::string_view right_title;
    std::string_view right_text;
};

constexpr std::array <tab_page, 3> pages{{
    {"Army", "Strength", "Knights   4\nArchers   6\nScouts    2\nMoves     3 of 5",
     "Orders", "Hold the bridge\nuntil relieved.\nDo not pursue."},
    {"City", "Production", "Pikemen   3 turns\nArchers   4 turns\nWalls     8 turns\nTemple   12 turns",
     "Defence", "Garrison  5\nTowers    2\nWalls     none\nMorale    high"},
    {"Spells", "Known", "Fireball\nTeleport\nHeal\nFog", "Mana", "38 of 50\n+4 a turn"},
}};

class group_box_tabs_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::mouse_button::left)) {
                for (std::size_t i = 0; i < pages.size(); ++i) {
                    if (over(tab_area(i), in.pointer().render)) {
                        m_selected = i;
                    }
                }
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, desktop);
            const neutrino::rect window{60, 55, 520, 250};
            neutrino::draw_rect_fill(window, face);
            neutrino::draw_rect(window, black);
            draw_bevel(neutrino::rect{window.x + 1, window.y + 1, window.w - 2, window.h - 2}, 2, light, shade);

            // The tabs not chosen, then the page, then the chosen tab over the page's edge.
            for (std::size_t i = 0; i < pages.size(); ++i) {
                if (i != m_selected) {
                    draw_tab(tab_area(i), pages[i].tab, false);
                }
            }
            draw_bevel(page_area, 2, light, shade);
            draw_tab(tab_area(m_selected), pages[m_selected].tab, true);

            const tab_page& p = pages[m_selected];
            draw_group_box(neutrino::rect{page_area.x + 16, page_area.y + 20, 216, 150}, p.left_title, p.left_text);
            draw_group_box(neutrino::rect{page_area.x + 248, page_area.y + 20, 224, 150}, p.right_title,
                           p.right_text);
        }

    private:
        static constexpr neutrino::rect page_area{76, 95, 488, 194};

        [[nodiscard]] static neutrino::rect tab_area(std::size_t i) {
            return {page_area.x + 4 + static_cast <int>(i) * 84, page_area.y - 26, 84, 26};
        }

        // A tab: a bevel on its top and sides, open at the bottom. The chosen one is two
        // pixels larger to the sides and below, three above, and covers the page's top edge
        // beneath it.
        void draw_tab(neutrino::rect r, std::string_view label, bool chosen) {
            if (chosen) {
                r = neutrino::rect{r.x - 2, r.y - 3, r.w + 4, r.h + 5};
            }
            const int x1 = r.x + r.w - 1;
            const int y1 = r.y + r.h - 1;
            neutrino::draw_rect_fill(r, face);
            neutrino::draw_line(r.x, r.y + 2, r.x, y1, light);          // left
            neutrino::draw_line(r.x + 1, r.y + 1, r.x + 1, y1, light);
            neutrino::draw_line(r.x + 2, r.y, x1 - 2, r.y, light);      // top
            neutrino::draw_line(r.x + 2, r.y + 1, x1 - 2, r.y + 1, light);
            neutrino::draw_line(x1, r.y + 2, x1, y1, black);             // right
            neutrino::draw_line(x1 - 1, r.y + 1, x1 - 1, y1, shade);
            if (!chosen) {
                neutrino::draw_line(r.x, y1, x1, y1, light);              // the page's edge runs under it
            }
            neutrino::draw_text(neutrino::point{r.x + r.w / 2, r.y + (chosen ? 6 : 5)}, label, m_font,
                                {.color = black, .align = neutrino::text_align::center});
        }

        // An etched frame -- a dark line with a light one beside it -- whose top edge
        // breaks where the title is.
        void draw_group_box(neutrino::rect r, std::string_view title, std::string_view text) {
            const neutrino::dim t = neutrino::measure(title, m_font);
            const int top = r.y + t.height / 2;
            const int gap_from = r.x + 8;
            const int gap_to = gap_from + t.width + 8;
            const int x1 = r.x + r.w - 2;
            const int y1 = r.y + r.h - 2;
            for (const auto& [d, c] : {std::pair{0, shade}, std::pair{1, light}}) {
                neutrino::draw_line(r.x + d, top + d, gap_from, top + d, c);          // top, left of the title
                neutrino::draw_line(gap_to, top + d, x1 + d, top + d, c);             // top, right of it
                neutrino::draw_line(r.x + d, top + d, r.x + d, y1 + d, c);            // left
                neutrino::draw_line(r.x + d, y1 + d, x1 + d, y1 + d, c);              // bottom
                neutrino::draw_line(x1 + d, top + d, x1 + d, y1 + d, c);              // right
            }
            neutrino::draw_text(neutrino::point{gap_from + 4, r.y}, title, m_font, {.color = black});
            neutrino::draw_text(neutrino::point{r.x + 14, r.y + t.height + 10}, text, m_font, {.color = black});
        }

        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
        std::size_t m_selected = 0;
};
```

The full source is `tutorials/howto/panels_and_menus/group_box_tabs.cc`; `neutrino_howto 27` opens it, and Escape goes back to the cards.

**Notes.**

- On a plain panel a group box can be a whole frame with the title drawn over a rectangle of the panel's colour. The two-part edge works over a picture too.
- `m_selected` is all the state the tabs need: `render()` picks the page's content from it.
- Drawing order is the whole trick: the painter draws in call order, later over earlier ([Drawing order](../concepts/drawing/painter.md#drawing-order)).
- The tables line up because the VGA font is monospaced: every character is 8 pixels wide.

---

## See also

- [The painter](../concepts/drawing/painter.md): the clip, the painter state and drawing order.
- [Text](../concepts/drawing/text.md): `draw_text`, `measure`, `wrap` and alignment.
- [Layers](../concepts/drawing/layers.md): on-demand layers and the style, `scale` and `pivot` included.
- [Pictures and textures](../concepts/drawing/pictures-and-textures.md): target textures, `compose()` and `on_lost()`.
- [HUD and text](./hud-and-text.md): bars, counters and text effects.
- [The UI](../concepts/ui.md) and [drawing tutorial, part 14](../tutorial/drawing/14-ui-panel.md): a Nuklear panel with real widgets.
- [Drawing tutorial, part 11](../tutorial/drawing/11-pause-overlay.md): a pause overlay over a game that stops.
