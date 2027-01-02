---
sidebar_position: 16
title: "Part 16: Layer Effects and Transitions"
description: The night lake wobbling under a still HUD and brix's board turned in 3-D, each a layer whose style holds a mesh effect, and the two scenes switched by keys through each of neutrino's transitions — crossfade, fade through black, wipe, slide and Doom's melt.
---

# Part 16: Layer Effects and Transitions

In [part 15](./15-meshes-and-effects.md) you drew pictures through meshes yourself, in `render()`. A layer can be drawn through a mesh too, by putting the effect in its style: nothing is drawn differently, and the compositor bends the layer as it combines the scene's layers. In this part two scenes do that, and switch to each other through neutrino's transitions.

| Scene | What it shows | Engine API |
|---|---|---|
| The night lake | The scenery and the boat wobble as if seen through warm air; the HUD over them stays still | one `wave_horizontal` in two layers' styles, by `std::ref` |
| brix's board | A board drawn once into a 96×96 layer, turned in 3-D every frame | `rotate_3d` in the layer's style, `destination` |
| The switch | Each key changes the scene through one transition | `replace_scene(next, t)`; `crossfade`, `fade_through`, `wipe`, `slide`, `melt` |

The full source is `tutorials/drawing/16_layer_effects_and_transitions.cc`. Layer effects are described under [Effects on layers](../../concepts/drawing/meshes-and-effects.md#effects-on-layers), transitions under [Transitions](../../concepts/drawing/scene-pictures-and-transitions.md#transitions).

---

## The theory

### A layer through a mesh

A layer is combined as one quad: its texture on a rectangle, placed by its style, moved, scaled and turned. Give the style effects and the quad becomes a grid, as in `draw_mesh`. The grid is laid where the flat style puts the layer, the effects move its corners, and the layer's texture is drawn through it.

The flat style always comes first. A layer scaled 2% about the centre and then waved is waved where the scaling put it.

### One wave over several layers

A wave moves each row of a grid sideways by a sine of the row's place on the grid. Two layers on the same rectangle, with the same grid and the same wave, have their rows in the same places and move them alike. A point of the boat and the point of the lake under it move together, so the boat stays on its water. A layer with no effects, the HUD, stays still.

This is how one effect goes over several layers: the same effect in each layer's style. To warp several layers as one picture instead, a compositor can draw them into one texture with `compose()` and draw that through the effect.

### A transition

`replace_scene(next, t)` keeps the window's last frame, the *old picture*, and makes the change at once. The old scene leaves. The new one enters and is held: it is drawn, but its `fixed_update()` is not called until the transition ends. Each frame the transition draws the old picture, or part of it, over the new scene.

| Transition | Fields (defaults) | What it does |
|---|---|---|
| `crossfade` | `duration` (0.5 s) | the old picture fades out |
| `fade_through` | `duration` (1 s), `color` (black) | the old picture fades to the colour, then the colour fades out |
| `wipe` | `duration` (0.5 s), `direction` (left) | an edge moves across and uncovers the new scene |
| `slide` | `duration` (0.5 s), `direction` (left) | the whole old picture slides out |
| `melt` | `columns` (160), `speed` (1), `seed` (0) | Doom's: the old picture falls in columns, each after a delay of its own |

Doom's melt counts in its own ticks, 35 a second. Each column waits 0 to 15 ticks: the first a random number of them, each next one its neighbour's wait, the same, one more or one fewer, kept within 0 to 15. Then it falls faster and faster: 1, 2, 4, 8 and 16 rows in its first ticks, 8 rows a tick after, a row being 1/200 of the screen's height. A melt takes at most 1.2 s at speed 1, at any screen size. Between ticks a column moves smoothly, so it moves at every fixed step.

The delays come from the seed, and the same seed falls the same way on every machine. A melt is given seed 0 unless the game gives another, so every plain `melt{}` falls the same way. This part counts its melts and gives each one a seed of its own.

---

## The mechanics

### Step 1: The lake, waved

The lake has the three layers of [part 6](./06-layers.md): the scenery, drawn once; the boat and the buoys, in a 320×180 layer of their own; the HUD, redrawn when what it shows changes. The scenery's and the boat's styles are the same: scaled up 2%, so a row moved sideways never pulls the scenery's edge into the screen, and a grid of one column and 120 rows:

```cpp
[[nodiscard]] neutrino::layer_style wobbled() {
    return {.scale = 1.02f, .grid = neutrino::grid_size{1, 120}};
}
// ...
explicit lake_scene(std::shared_ptr <switching> s)
    : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand, .style = wobbled()})),
      m_world(declare_layer({.size = neutrino::dim{world_w, world_h}, .style = wobbled()})),
      m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_switching(std::move(s)) {
    // One wave, the scene's, in both styles: advancing it moves both.
    style_of(m_scenery).effects = {std::ref(m_wobble)};
    style_of(m_world).effects = {std::ref(m_wobble)};
}
```

The wave is a member, `wave_horizontal m_wobble{.amplitude = 2.5f, .frequency = 3.0f, .speed = 0.4f}`. Both styles hold a reference to it, so `fixed_update()` advances it once and both layers move:

```cpp
m_wobble.advance(dt);
```

A style can also hold a copy of an effect, `effects = {m_wobble}`. Then the scene sets the list again whenever the effect changes.

### Step 2: The board, turned

The board is a layer of its own, 96×96 pixels, stretched onto 192×192 render units in the middle of the screen by its style's `destination`. It is drawn once, with the drawing [part 15](./15-meshes-and-effects.md) used (`common/brix_board.hh`), and again only if the GPU loses it:

```cpp
m_board(declare_layer({.size = neutrino::dim{brix_board::pixels, brix_board::pixels},
                       .redraw = neutrino::redraw_mode::on_demand,
                       .style = {.destination = board_place}})),
// ...
style_of(m_board).effects = {std::ref(m_turn)};
// ...
void render() override {
    // ... the background layer ...
    if (neutrino::needs_redraw(m_board)) {
        WITH_LAYER(m_board) {
            brix_board::draw();
        }
    }
    // ...
}
```

`fixed_update()` swings the turn's angles, and the layer follows:

```cpp
m_turn.yaw = 35.0f * static_cast <float>(std::sin(0.8 * m_time));
m_turn.pitch = 25.0f * static_cast <float>(std::sin(0.6 * m_time));
```

Part 15 drew the same board into a texture and drew that through a mesh in `render()` every frame. Here `render()` draws the board once, and the compositor turns the layer every frame.

### Step 3: The switch

Both scenes answer the same keys. The arrows set the direction of the next wipe or slide, and the letters replace the scene with the other one through a transition:

```cpp
neutrino::transition t;
if (in.pressed(neutrino::key::m)) {
    t = neutrino::melt{.seed = s.next_seed++};
} else if (in.pressed(neutrino::key::c)) {
    t = neutrino::crossfade{};
} else if (in.pressed(neutrino::key::f)) {
    t = neutrino::fade_through{};
} else if (in.pressed(neutrino::key::w)) {
    t = neutrino::wipe{.direction = s.direction};
} else if (in.pressed(neutrino::key::s)) {
    t = neutrino::slide{.direction = s.direction};
}
if (!t) {
    return false;
}
neutrino::replace_scene(make_other(), std::move(t));
```

A built-in is a struct of fields, written with designated initialisers, and becomes a `transition` when it is given. The scenes come and go, so what they share, the direction and the next melt's seed, lives in a `switching` struct both hold through a `std::shared_ptr`.

The new scene is held while the transition runs: its keys do nothing until the old picture is gone, and the board under a melt stands still.

---

## The engine side

What happens when a layer with effects is combined, and when a scene changes through a transition:

- **A layer's effects run in render units,** on the grid laid where the flat style puts the layer. The grid, unset, is sized from the layer: 21×21 for a layer 640 units wide, enough for a turn in 3-D to stray under half a unit. A wave wants more rows than that, so the lake sets its own grid. Every corner's colour starts as the style's `tint`, its alpha as the `opacity`, and the blend is the style's. With no effects the layer is one quad, exactly as before.
- **The mouse** reaches a UI on a bent layer through its flat style only: it is clicked where the unbent layer would be.
- **The old picture** is the window's last frame before the change, the pinned scene excepted: the visible scenes are drawn again at the change, and the window's pixels in the render area are kept, on the window's pixel grid, so the picture lands where it was on every renderer. Where the render area reaches past a small window, the picture holds nothing, and a slide or a melt shows the new scene there. It is freed when the transition ends.
- **A translucent clear shows darker in the old picture.** The scenes are drawn again into a texture, which holds colour premultiplied, as every target does, while the window holds colour as it is drawn. Where a bottom scene's translucent clear shows, the old picture holds it times its alpha, so the transition's first frame is darker there than the window was. An opaque clear shows as on the window; `screenshot()` shows the window as it is.
- **The new scene is held.** It enters at once and is drawn under the transition, with no `fixed_update()` and no input. It gets `on_pause` right after `on_enter`, `on_resume` when the transition ends, and its first `fixed_update()` at the next step. A timed transition ends at the fixed step nearest its duration.
- **A change while a transition runs ends it first.** The new change's old picture is the screen as it shows then, the running transition included.
- **Each built-in checks its fields when it is given:** a duration that is not finite or below 0, a speed that is not finite or not above 0, columns outside 1 to 4096, a colour that is not opaque, a direction that is not one of the four. A failed check throws, and a game's code that throws ends the application.

:::note[The software renderer]
On SDL's software renderer a wave over many rows costs a lot: the debug build draws the lake at a few frames a second there. GPU renderers draw it at full speed.
:::

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 16
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 16` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| M | To the other scene through Doom's melt, with the next seed |
| C | Through a crossfade |
| F | Through a fade to black |
| W | Through a wipe, in the direction set |
| S | Through a slide, in the direction set |
| Arrows | The direction of the next wipe or slide |
| Escape | Back to the cards |

---

## Summary

- A layer's style can hold mesh effects: `style_of(id).effects = {...}`. The grid is laid where the flat style puts the layer, and the compositor draws the layer through it. `grid` sets the cells.
- A style holds an effect by copy or through `std::ref` to one the scene keeps and changes in `fixed_update()`.
- The same effect on the same grid in several layers' styles moves them alike; a layer without it stays still.
- `push_scene`, `pop_scene` and `replace_scene` take a transition. The old picture is the window's last frame, and the new scene is held under it until the transition ends.
- The built-ins are `crossfade`, `fade_through`, `wipe`, `slide` and `melt`, structs of fields with defaults, checked when given. A game's own transition is any type with `update()`, `draw()` and `finished()`.
- Doom's melt falls the same way for the same seed, on every machine; give each melt its own seed for variety.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to the **[Drawing concept pages](../../concepts/drawing/index.md)** for the full reference.
