---
title: "Case study: a brick breaker"
description: Planning the picture of a fixed-screen arcade game — a 320×200 brick breaker with a backdrop drawn once, bricks redrawn only when one breaks, sprites every frame, a HUD that stays bright, and the darkness, flashes, fades, shakes, level intro and game-over screen done with layers.
---

# Case study: a brick breaker

A brick breaker on a fixed 320 × 200 screen: a paddle at the bottom, balls, a wall of bricks, capsules that fall when a brick breaks, enemies that drift down, sparks where the ball hits. Around the playfield, walls and a score panel. On top of the basic game, the effects that make it feel alive:

- the level starts by fading in from white, while "LEVEL 07" slides in letter by letter;
- a darkness capsule darkens the playfield for a while, then it brightens back;
- dynamite flashes the screen white and shakes it;
- losing the last ball fades the playfield to black;
- game over dims the frozen game under a panel;
- a console slides down over the game, which stops under it.

The game is modelled on Krypton Egg, whose port lives in neutrino's `games/ke`. This page plans its picture with the six questions of [Planning a game's picture](./planning-a-games-picture.md).

---

## 1. Resolution

The art is drawn for 320 × 200 pixels. Every art pixel should be a crisp block on any screen, and a ball should never sit between two pixels:

```cpp
cfg.logical_size = neutrino::dim{320, 200};
cfg.scale = neutrino::scale_mode::integer_scale;
cfg.snap = neutrino::pixel_snap::logical;
```

Every position in the game is now a 320 × 200 pixel. Balls move in floats (`render_pos`) and land on whole pixels when drawn.

---

## 2. Scenes

| Scene | Flags | Why a scene |
|---|---|---|
| title | default | its own input and its own picture |
| play | default | the game |
| game over | `pauses_below` | the game must stop and stay visible under it; it has its own input (a key to restart) |
| console | `pauses_below`, pinned | opens over any scene, stops the game while open |

Game over is a scene rather than a flag in the play scene: the play scene never checks whether the game is over to decide what to update or draw. Pushing the game-over scene stops it.

---

## 3. What changes how often

| Part | Changes | So |
|---|---|---|
| walls, the score panel's frames, the level's background tile | when the level changes | an on-demand layer: the **backdrop** |
| the bricks | when a brick is hit: a few times a second at most | an on-demand layer: the **bricks** |
| paddle, balls, capsules, enemies, sparks | every frame | an every-frame layer: the **play** layer |
| the score and lives | when they change, but they are a few characters | drawn every frame on the **HUD** layer; not worth a layer kept |

The bricks are the interesting case. A wall of 150 bricks drawn every frame is 150 draws; on an on-demand layer it is one copy a frame and 150 draws only when one breaks. The play scene keeps a flag, set by the game whenever a brick changes:

```cpp
WITH_LAYER(m_bricks) {
    if (neutrino::needs_redraw(m_bricks) || m_bricks_changed) {
        neutrino::clear();
        for (const brick& b : m_level.bricks()) {
            neutrino::draw_picture(b.at, m_sheet.address(b.frame()));
        }
        m_bricks_changed = false;
    }
}
```

`needs_redraw` covers the first frame and the cases where the engine lost the layer's pixels; the flag covers the game's own changes. A broken brick that slides away is drawn on the play layer, as a moving thing, from the moment it breaks.

---

## 4. What moves together

The effects decide the layers. The darkness, the fade to black and the shake apply to the **playfield**: backdrop, bricks and sprites. They must not apply to the **score**: a player in the dark still reads their score. The flash and the fade from white apply to everything. So, bottom to top:

| Layer | Redraw | Style |
|---|---|---|
| `m_backdrop` | on demand | tinted dark by darkness and death, shaken |
| `m_bricks` | on demand | the same |
| `m_play` | every frame | the same |
| `m_hud` | every frame | none: always bright and still |
| `m_light` | every frame | `blend_mode::add`: white light added over everything |

```cpp
play_scene()
    : m_backdrop(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_bricks(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_play(declare_layer()),
      m_hud(declare_layer()),
      m_light(declare_layer({.style = {.blend = neutrino::blend_mode::add}})) {
}
```

Three layers share the playfield's style, so a helper sets it on each, from `fixed_update()`:

```cpp
void play_scene::style_playfield(neutrino::color tint, neutrino::render_delta shake) {
    for (const neutrino::layer_id id : {m_backdrop, m_bricks, m_play}) {
        style_of(id).tint = tint;
        style_of(id).offset = shake;
    }
}
```

The style is applied when the layers are combined, so a tinted on-demand layer is not redrawn: its kept pixels are combined darker.

---

## 5. The camera

There is none: the playfield is the screen. Everything is drawn at `point`s and `render_pos`es.

---

## 6. The effects

All of them are numbers the scene keeps, moved in `fixed_update()` and applied through the layers' styles. `render()` draws the game the same way whatever is going on.

### Darkness, and the fade to black

A tint multiplies the colour, so a grey tint darkens and black hides. Both effects are one `float`, the brightness of the playfield:

```cpp
// fixed_update(): darkness drops to a quarter, holds, then returns over its last second.
float brightness = 1.0f;
if (m_darkness_left > 0.0f) {
    m_darkness_left -= dt.count();
    brightness = m_darkness_left > 1.0f ? 0.25f : 0.25f + 0.75f * (1.0f - m_darkness_left);
}
if (m_dying) {
    brightness *= std::max(0.0f, 1.0f - m_dying_for / 0.8f);    // to black in 0.8 s
}
const auto v = static_cast <std::uint8_t>(std::lround(255.0f * std::clamp(brightness, 0.0f, 1.0f)));
style_playfield(neutrino::color{v, v, v}, shake_offset());
```

A palette game did this by rewriting its palette; here the playfield's pixels never change, only how they are combined.

### The flash, and the fade in from white

A tint cannot brighten, so white light is **added**. The light layer, combined with `add`, holds a white rectangle over the whole screen, as bright as the flash is now:

```cpp
// render()
if (m_flash > 0.0f) {
    WITH_LAYER(m_light) {
        const auto a = static_cast <std::uint8_t>(std::lround(255.0f * m_flash));
        neutrino::draw_rect_fill(neutrino::rect{0, 0, 320, 200}, neutrino::color{255, 255, 255, a});
    }
}

// fixed_update(): dynamite sets m_flash = 1 and m_shake_for = 0.3f; the level's start sets m_flash = 1.
m_flash = std::max(0.0f, m_flash - dt.count() / 0.5f);          // gone in half a second
```

A layer not drawn into in a frame is not combined, so the light layer costs nothing between flashes. The level's fade in from white is the same flash, started at 1 when the level begins.

### The shake

The shake moves the playfield's layers, not the things on them:

```cpp
neutrino::render_delta play_scene::shake_offset() {
    if (m_shake_for <= 0.0f) {
        return {};
    }
    const int reach = static_cast <int>(std::ceil(4.0f * m_shake_for / 0.3f));   // 4 px, dying away
    return {static_cast <float>(neutrino::random::between(-reach, reach)),
            static_cast <float>(neutrino::random::between(-reach, reach))};
}
```

A layer's offset is a `render_delta`, in floats, so a layer can move by a fraction of a render unit; the shake jumps by whole units, as pixel art moves. The HUD and the light stay still. A shaken layer uncovers a strip a few pixels wide at the screen's edge, where the base layer shows through; fill the base layer with the walls' colour at the start of `render()` (`neutrino::draw_rect_fill(neutrino::rect{0, 0, 320, 200}, wall_colour)`, with no layer pushed), and the edge looks steady.

### The level intro

"LEVEL 07" slides in on the HUD layer, letter by letter, each starting a little after the one before. The letters' end positions come from the font, so they spell the word wherever they land:

```cpp
void play_scene::draw_intro() {
    const std::string text = std::format("LEVEL {:02}", m_level_number);
    const neutrino::dim size = neutrino::measure(text, m_font, {.scale = 2.0f});
    const int left = 160 - size.width / 2;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const float t = std::clamp((m_intro_time - 0.06f * static_cast <float>(i)) / 0.4f, 0.0f, 1.0f);
        const float eased = 1.0f - (1.0f - t) * (1.0f - t);                 // fast, then slowing
        const int end_x = left + neutrino::offset_of(text, m_font, i, {.scale = 2.0f}).x;
        const int x = static_cast <int>(std::lround(std::lerp(-20.0f, static_cast <float>(end_x), eased)));
        neutrino::draw_text(neutrino::point{x, 90}, std::string_view{text}.substr(i, 1), m_font, {.scale = 2.0f});
    }
}
```

### Sprites, pivots and order

Balls, sparks and capsules are held by their centre, so the game's positions are their centres and nothing subtracts half a frame:

```cpp
WITH_LAYER(m_play) {
    for (const capsule& c : m_capsules) {
        neutrino::draw_sprite(c.at, c.anim, {.pivot = neutrino::anchor::centre});
    }
    for (const enemy& e : m_enemies) {
        neutrino::draw_sprite(e.at, e.anim);                               // the frames' own pivots
    }
    for (const ball& b : m_balls) {
        neutrino::draw_picture(b.at, m_sheet.address(b.frame()), {.pivot = neutrino::anchor::centre});
    }
    neutrino::draw_picture(m_paddle.at, m_sheet.address(m_paddle.frame()), {.pivot = neutrino::anchor::bottom_centre});
    for (const spark& s : m_sparks) {
        neutrino::draw_sprite(s.at, s.anim, {.pivot = neutrino::anchor::centre});
    }
}
```

The order of the loops is the order on screen: sparks over balls over enemies. Enemies whose frames differ in size carry their pivot in each frame, so they stay aligned as they animate. A spark is a `sprite_instance` played once; `fixed_update()` advances it and removes it when `finished()`.

### Game over

The game-over scene draws over the stopped game. It is an overlay, so it cannot darken the game with a `mul` layer: it draws translucent black over the whole screen, then its panel:

```cpp
class game_over_scene final : public neutrino::base_scene {
    public:
        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::pauses_below;
        }
        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, 320, 200}, neutrino::color{0, 0, 0, 160});
            neutrino::draw_rect_fill(neutrino::rect{90, 80, 140, 40}, neutrino::colors::black);
            neutrino::draw_rect(neutrino::rect{90, 80, 140, 40}, neutrino::colors::white);
            neutrino::draw_text(neutrino::point{160, 88}, "GAME OVER\nPRESS FIRE", m_font,
                                {.align = neutrino::text_align::center, .line_spacing = 4});
        }
        // ...
};
```

### The console

The console is a scene of its own with one layer, its panel, which slides down by its layer's offset as it opens. It has `pauses_below`, so the game stops under it, and it is drawn translucent, so the game shows through. See [Panels and menus](../howto/panels-and-menus.md) for a panel that slides.

---

## What this plan bought

- `render()` draws the game; it never checks for darkness, flashes, shakes or fades.
- Each effect is a number or two in `fixed_update()`, applied through a style field.
- The backdrop and bricks are drawn when they change, not every frame.
- The score stays readable in the dark, because it is on its own layer.
- Game over and the console stop the game without the play scene knowing.

[Planning a game's picture](./planning-a-games-picture.md) · [A falling-gem puzzle](./a-puzzle-games-picture.md) · [A strategy map](./a-strategy-maps-picture.md)
