---
title: "Case study: a falling-gem puzzle"
description: Planning the picture of a puzzle game — a board on layers of its own size, drawn once per move, with moving gems, a pulsing cursor and lasers over it, crop tricks for sinking and shrinking gems, a board that turns over in 3-D, animated backgrounds, a pause screen and a dialog that opens from its middle.
---

# Case study: a falling-gem puzzle

A falling-gem puzzle: a board of 12 × 12 cells, 16 pixels each. Gems fall under gravity and vanish in threes; the player moves a cursor and pushes gems. The board has its own furniture: swamps that swallow gems, portals that teleport them, lasers that destroy them, bricks that crumble under them, a clock that turns gravity upside down. Behind the board an animated background changes from level to level: a starfield, plasma, aurora. Around it, a score panel.

The game is modelled on brix, a puzzle the neutrino author wrote. This page plans its picture with the six questions of [Planning a game's picture](./planning-a-games-picture.md).

---

## 1. Resolution

The art is 16-pixel tiles and an 8 × 8 font: pixel art at 320 × 200.

```cpp
cfg.logical_size = neutrino::dim{320, 200};
cfg.scale = neutrino::scale_mode::integer_scale;
cfg.snap = neutrino::pixel_snap::logical;
```

---

## 2. Scenes

| Scene | Flags | Why |
|---|---|---|
| title | default | its own background and input |
| play | default | the game |
| pause | `pauses_below` | stops the game, shows it under a moving pattern |
| level complete | `pauses_below` | a dialog over the frozen board, counting the time left into the score |

---

## 3. What changes how often

| Part | Changes | So |
|---|---|---|
| the settled gems, walls, swamps, portals, bricks | when a move ends | an on-demand layer: the **board** |
| falling and pushed gems, the cursor, lasers, explosions | every frame | an every-frame layer: the **pieces** |
| the background | every frame, but it is soft and large | an every-frame layer at **half resolution** |
| the score panel's frame | never | drawn on the HUD layer; cheap |
| the score, the clock | every second or so | drawn on the HUD layer every frame |

The board is the core of the plan. Between moves nothing on it changes, so it is drawn once per move. While a gem falls, the gem leaves the board and is drawn on the pieces layer, at its moving position; when it lands it goes back to the board, and the board is drawn again.

---

## 4. What moves together

The board and the pieces on it turn over together when gravity flips, so they are **two layers in the same place**: each has the board's size, 192 × 192, and the board's place on the screen as its destination. Positions on them are board pixels: cell (c, r) is at (16c, 16r), wherever the board is on the screen.

```cpp
static constexpr neutrino::rect board_on_screen{112, 4, 192, 192};

play_scene()
    : m_background(declare_layer({.size = neutrino::dim{160, 100}})),          // stretched over the screen
      m_board(declare_layer({.size = neutrino::dim{192, 192},
                              .redraw = neutrino::redraw_mode::on_demand,
                              .style = {.destination = neutrino::to_render_rect(board_on_screen)}})),
      m_pieces(declare_layer({.size = neutrino::dim{192, 192},
                               .style = {.destination = neutrino::to_render_rect(board_on_screen)}})),
      m_hud(declare_layer()) {
}
```

- **The background at 160 × 100** is a quarter of the pixels, stretched by 2 with nearest filtering. A plasma or a starfield loses nothing, and costs a quarter.
- **The board layers' destination** puts them on the screen. Moving the board — centring it, sliding it in at the start — is one field.
- **The HUD** is drawn at screen positions, beside the board.

---

## 5. The camera

None: the board is fixed on the screen. The pointer maps to a cell by subtracting the board's place:

```cpp
const neutrino::render_pos p = in.pointer().render;
const int col = static_cast <int>(std::floor((p.x - board_on_screen.x) / 16.0f));
const int row = static_cast <int>(std::floor((p.y - board_on_screen.y) / 16.0f));
```

---

## 6. The effects

### The board, once per move

```cpp
WITH_LAYER(m_board) {
    if (neutrino::needs_redraw(m_board) || m_board_changed) {
        neutrino::clear();
        for (int r = 0; r < 12; ++r) {
            for (int c = 0; c < 12; ++c) {
                if (const auto tile = m_level.settled(c, r)) {
                    neutrino::draw_picture(neutrino::point{16 * c, 16 * r}, m_tiles.address(*tile));
                }
            }
        }
        m_board_changed = false;
    }
}
```

A crumbling brick that advances a stage sets `m_board_changed`, as a landing gem does.

### A pulsing cursor

Three nested rectangles, the inner and outer fading in opposite phase, the middle one steady: the cursor seems to breathe. Yellow when free, white while holding a gem:

```cpp
const float pulse = 0.5f + 0.5f * std::sin(m_time * 6.0f);
const neutrino::color base = m_holding ? neutrino::colors::white : neutrino::colors::yellow;
const neutrino::rect cell{16 * m_cursor.x, 16 * m_cursor.y, 16, 16};
const auto alpha = [](float a) { return static_cast <std::uint8_t>(std::lround(255.0f * a)); };
WITH_LAYER(m_pieces) {
    neutrino::draw_rect(neutrino::rect{cell.x - 1, cell.y - 1, 18, 18}, neutrino::color{base.r, base.g, base.b, alpha(pulse)});
    neutrino::draw_rect(cell, base);
    neutrino::draw_rect(neutrino::rect{cell.x + 1, cell.y + 1, 14, 14}, neutrino::color{base.r, base.g, base.b, alpha(1.0f - pulse)});
}
```

### A laser

One wide line whose alpha peaks in its middle, drawn with `add` so it lights what it crosses, its brightness on a triangle wave:

```cpp
neutrino::line_params beam;
beam.width = 5.0f;
const float glow = 0.6f + 0.4f * std::abs(std::fmod(m_time * 4.0f, 2.0f) - 1.0f);        // a triangle wave
const auto a = [&](float k) { return neutrino::color{255, 40, 40, static_cast <std::uint8_t>(255.0f * k * glow)}; };
beam.width_gradient = {a(0.1f), a(0.5f), a(1.0f), a(0.5f), a(0.1f)};
WITH_LAYER(m_pieces) {
    WITH_STATE() {
        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
        neutrino::draw_line(m_laser.from, m_laser.to, beam);   // board pixels, as on the board
    }
}
```

### Sinking and shrinking: crop

A gem sinking into a swamp moves down while rows are cropped off its bottom, so its lower part disappears into the swamp's surface. A gem going through a portal is cropped from all four sides, shrinking to its middle:

```cpp
// sinking: t from 0 to 1
const int sunk = static_cast <int>(std::lround(16.0f * t));
neutrino::draw_picture(neutrino::point{gem.x, gem.y + sunk}, m_tiles.address(gem.tile), {.crop = {.bottom = sunk}});

// through a portal
const int in = static_cast <int>(std::lround(8.0f * t));
neutrino::draw_picture(neutrino::point{gem.x, gem.y}, m_tiles.address(gem.tile),
                       {.crop = {.left = in, .top = in, .right = in, .bottom = in}});
```

`crop` takes pixels off the picture's own edges and leaves the rest where it was, so no clip, no extra texture, and no arithmetic on the picture's position is needed.

### The level's start: tiles grow in

At the start of a level the tiles grow from their centres, the middle of the board first. Each tile is drawn held by its centre, scaled by its own progress:

```cpp
for (int r = 0; r < 12; ++r) {
    for (int c = 0; c < 12; ++c) {
        const float from_middle = std::hypot(static_cast <float>(c) - 5.5f, static_cast <float>(r) - 5.5f);
        const float t = std::clamp((m_intro - 0.05f * from_middle) / 0.3f, 0.0f, 1.0f);
        if (t > 0.0f) {
            neutrino::draw_picture(neutrino::point{16 * c + 8, 16 * r + 8}, m_tiles.address(m_level.tile(c, r)),
                                   {.pivot = neutrino::anchor::centre, .scale = t});
        }
    }
}
```

This runs on the pieces layer while the intro plays. Meanwhile the board layer is pushed but not drawn into, so it stays empty; when the intro ends, the game sets `m_board_changed` and the board is drawn whole.

### Gravity turns over

When the clock reverses gravity, the board turns over about its horizontal axis in a second. Both board layers get the same `rotate_3d`, by reference, so they turn as one:

```cpp
// when the flip starts
m_flip = neutrino::rotate_3d{.shade = 0.5f};
m_flipping = true;
style_of(m_board).effects = {std::ref(m_flip)};
style_of(m_pieces).effects = {std::ref(m_flip)};

// fixed_update()
if (m_flipping) {
    m_flip.pitch = std::min(180.0f, m_flip.pitch + 180.0f * dt.count());
    if (m_flip.pitch >= 180.0f) {                      // turned over: once
        m_flipping = false;
        m_level.reverse_rows();                          // the board now lies the other way up
        style_of(m_board).effects.clear();
        style_of(m_pieces).effects.clear();
        m_board_changed = true;
    }
}
```

Nothing is read back from the GPU and nothing is drawn differently: the layers are combined through a grid that turns. The `shade` darkens the half turned away. At 180° each tile shows upside down, as the back of the turned board; when the turn is dropped and the rows reversed, the tiles stand upright again, a change that symmetric gems hide.

### Backgrounds

Each background draws itself on the half-resolution layer. Those that are drawing — stars, aurora curtains, glowing lines — draw shapes with `add`. Those that are per-pixel maths — plasma, metaballs, fire — write the pixels of a **[canvas](../concepts/drawing/canvas.md)** of the layer's size on the CPU and `present()` it over the layer. An `indexed_canvas` holds a palette entry per pixel, as a VGA program did: the plasma writes entries, and the palette gives their colours.

```cpp
// A ramp through four colours, back to the first: it cycles without a seam.
[[nodiscard]] neutrino::palette plasma_palette() {
    neutrino::palette_builder b(256);
    b.ramp({{0, {20, 0, 60}}, {85, {200, 0, 120}}, {170, {255, 200, 40}}, {255, {20, 0, 60}}});
    return std::move(b).build();
}

// the member: 160 × 100 palette entries
neutrino::indexed_canvas m_plasma = neutrino::indexed_canvas::create(neutrino::dim{160, 100}, plasma_palette());

// fixed_update(): one entry per pixel
WITH_PIXELS(m_plasma, px) {
    for (int y = 0; y < px.height(); ++y) {
        const std::span <std::uint8_t> row = px.row(y);
        for (int x = 0; x < px.width(); ++x) {
            row[static_cast <std::size_t>(x)] = plasma(x, y, m_time);
        }
    }
}

// render()
WITH_LAYER(m_background) {
    m_plasma.present();                                            // over the whole layer, pixel for pixel
}
```

The pixels go up to the GPU at `present()`, when they were written or drawn on since the last one. A palette change recolours the canvas with no pixel rewritten, so a plasma can also be drawn once and set moving with `m_plasma.cycle_palette(0, 255)` at every step, as the palette-cycling demos did. See [Palettes](../concepts/drawing/canvas.md#palettes).

A background with trails — aurora, magic lines — draws on an **on-demand** layer that it never clears, and darkens it in big steps now and then, so what was drawn fades away; small steps would leave a haze, as 8-bit colour rounds them away. A full clear every frame would wipe the trails. See [Layers: building up a picture](../concepts/drawing/layers.md#building-up-a-picture).

### Pause: a pattern over the board

The pause scene stops the game and covers the board with a moving plasma, translucent so the board shows through. The plasma is one `rgba_canvas` of 48 × 48 cells, written in the pause scene's own `fixed_update()` as the background is, and shown stretched over the board's place:

```cpp
void pause_scene::render() {
    m_cells.present(board_on_screen);                              // alpha 128: the board shows through
    neutrino::draw_text(neutrino::point{208, 96}, "PAUSED", m_font, {.align = neutrino::text_align::center});
}
```

One draw, where 2304 small rectangles would be 2304.

### A dialog that opens from its middle

The level-complete dialog opens over 200 ms, from a line across its middle to its full height. The panel is drawn whole every frame, through a clip that grows:

```cpp
void level_complete_scene::render() {
    const float t = std::min(1.0f, m_open / 0.2f);
    const int h = static_cast <int>(std::lround(static_cast <float>(m_panel.h) * t));
    neutrino::painter_state s = neutrino::get_painter_state();
    s.clip = neutrino::rect{m_panel.x, m_panel.y + (m_panel.h - h) / 2, m_panel.w, h};
    WITH_STATE(s) {
        draw_panel();                                              // frame, text, score: as when open
    }
}
```

### Counting the time into the score

The score counts up as the time left drains, at a fixed rate, on the dialog:

```cpp
// fixed_update()
m_drain += dt.count() * 50.0f;                                     // 50 seconds of clock a second
while (m_drain >= 1.0f && m_time_left > 0) {
    m_drain -= 1.0f;
    --m_time_left;
    m_score += 10;
}
```

The displayed numbers are the game's state; the dialog draws them as they are.

---

## What this plan bought

- The board is drawn once per move; between moves it is one copy a frame.
- Two layers of the board's own size, put in place by a destination, give the board its own coordinates and let it move or turn as one.
- Sinking, teleporting and the intro are draw parameters (`crop`, `scale`, `pivot`), not extra textures.
- The gravity flip is a style field, animated: no pixels read back.
- The pause pattern and the per-pixel backgrounds are one canvas each, shown with one draw.

[Planning a game's picture](./planning-a-games-picture.md) · [A brick breaker](./an-arcade-games-picture.md) · [A strategy map](./a-strategy-maps-picture.md)
