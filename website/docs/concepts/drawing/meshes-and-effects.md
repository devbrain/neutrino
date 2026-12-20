---
title: Meshes and effects
description: Bending pictures, textures and whole layers through a grid — draw_mesh and mesh_params, the grid and how fine it must be, the seven built-in effects (waves, skews, perspective, pinch and punch, a turn in 3-D), effects of your own with per_corner or a function of the grid, and effects on layers.
---

# Meshes and effects

A picture is drawn as two triangles, and triangles can stretch, slant and turn a picture but never bend it. Lay a **grid** over the picture instead, move the grid's corners, and the picture bends with them: a flag waves, a card turns over in 3-D, a lens magnifies a map, a heat haze shimmers. Header: `<neutrino/video/painter/draw_mesh.hh>`, with the built-in effects in `mesh_effects.hh`.

```cpp
neutrino::wave_horizontal m_wave{.amplitude = 3.0f, .frequency = 1.5f, .speed = 1.0f};

void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    m_wave.advance(dt);                                           // the wave moves on
}

void render() override {
    neutrino::draw_mesh(neutrino::rect{100, 40, 120, 80}, m_flag.address(0), {m_wave}, {.grid = {2, 24}});
}
```

[Drawing tutorial, part 15](../../tutorial/drawing/15-meshes-and-effects.md) builds a flag, a card flip, a lens, a heat haze and a tilting board, and shows the grid of each.

---

## draw_mesh

```cpp
void draw_mesh(const rect& dst, atlas_address picture, effects, const mesh_params& params = {});
void draw_mesh(const rect& dst, const texture& source, effects, const mesh_params& params = {});
// and with a render_rect dst; effects is a braced list {a, b} or a std::span<const mesh_effect>
```

What one call does:

1. **Lays a grid** of `grid.cols × grid.rows` cells evenly over `dst`. Each corner shows the matching point of the source (or of `params.source` in it) and has `params.tint` as its colour.
2. **Runs the effects** in the order given, each on the grid the one before left.
3. **Draws the cells** as triangles, with the scene's painter state: its blend, clip and target.

`mesh_params`:

| Field | Default | Does |
|---|---|---|
| `grid` | 9 × 9 | cells across and down, 1 to 256 each |
| `tint` | white | every corner's starting colour; multiplies the source |
| `source` | all of it | the part of the source shown, in its own pixels: one frame of a sheet, part of a layer |
| `wrap` | `clamp` | for a texture: what shows where a corner points past its edges. `repeat` tiles it. A picture always clamps |

- **With no effects** a mesh is one copy, as `draw_picture` stretches it: the grid is unused.
- **A picture never shows its atlas neighbours.** An effect that reaches past a picture's edge stretches the edge pixels.
- **The source can be any texture**: a layer's, a frame composed with `compose()`, one of the game's own. Draw a whole screen into a texture once, then draw it through an effect every frame: a board tilting in 3-D, a ripple over the playfield.
- **A texture cannot be drawn into itself**: drawing a texture through a mesh while it is bound — inside its `compose()` or `WITH_TARGET` — throws. A layer's texture is reached in the compositor, through `composition::texture()`.
- An empty picture or a `dst` with no area draws nothing and calls no effect. A grid outside 1–256, an empty effect, a `source` outside the picture, or a corner that is not finite after the effects throws.

### How fine a grid

Inside each cell the source is spread evenly, so a curve is drawn as straight pieces, one per cell:

- **A wave needs cells along it, not across it.** A flag waving across needs many columns and a single row: `{.grid = {24, 1}}`; a haze moving rows sideways needs many rows: `{2, 32}`.
- **A turn in 3-D needs a grid both ways**, because a perspective squeezes the far part within each cell too. The default 9 × 9 is the fewest with which a 128-pixel picture, turned any way, strays under half a pixel from its true projection; a larger picture wants more.
- **A grid costs two triangles a cell.** 9 × 9 is 162 triangles: cheap. A full-screen 64 × 64 grid is 8192: still one draw, but measure before you put many of them on the screen.

---

## The built-in effects

Each is a value with named fields; a default-made one changes nothing. Keep them as scene members, change their fields in `fixed_update()`, and draw them in `render()`, so a paused scene's effects stand still. Distances are render pixels, angles degrees clockwise, and anchors are measured on the shape's box as the effects before left it.

| Effect | Fields | Does |
|---|---|---|
| `wave_horizontal` | `amplitude`, `frequency`, `phase`, `speed` | moves each row sideways along a sine: a flag, a heat haze, an underwater view |
| `wave_vertical` | as above | moves each column up and down along a sine: a wave running across, a rope bridge |
| `skew_horizontal` | `angle` (−90 to 90) | slants the shape: the top moves right, the bottom left. Italic text, a speed lean |
| `skew_vertical` | `angle` (−90 to 90) | slants the other way: the right side moves down |
| `perspective` | `top`, `bottom` | narrows the rows from top to bottom: a road running away, a scrolling title crawling into the distance |
| `pinch_punch` | `centre`, `radius`, `amount` | pushes the corners near the centre out (`amount` above 0: a bulge, a lens) or pulls them in (below 0: a pinch, a black hole) |
| `rotate_3d` | `pitch`, `yaw`, `roll`, their `_speed`s, `pivot`, `perspective`, `shade` | turns the shape in 3-D about its pivot and projects it: a card flip, a board tilting away, a spinning coin. `shade` darkens the far parts |

**Moving effects advance themselves.** The waves have `advance(dt)`, which moves the phase by `speed` waves a second; `rotate_3d`'s `advance(dt)` adds each angle's speed. Without speeds, set the fields yourself.

```cpp
// A card turning over: past 90° draw the back picture, turned 180° less, so it reads the right way round.
void render() override {
    const bool back = m_turn.yaw > 90.0f && m_turn.yaw < 270.0f;
    neutrino::rotate_3d shown = m_turn;
    if (back) {
        shown.yaw -= 180.0f;
    }
    neutrino::draw_mesh(m_card_rect, m_cards.address(back ? card_back : card_face), {shown});
}
```

**Effects combine.** `{m_wave, m_turn}` turns a waving flag in 3-D; the order matters, as each runs on what the one before left. `std::ref(m_turn)` passes a member without copying it; `{m_turn}` copies it, which is fine for small values.

---

## Effects of your own

An effect is any callable that takes the whole grid: `mesh_effect` is `std::function<void(mesh_grid&)>`. A `mesh_grid` gives each corner, a `vertex` — its `position`, its `color` and its `uv`:

| Member | Gives |
|---|---|
| `cols()`, `rows()` | the cells across and down; there are one more corners each way |
| `at(col, row)` | corner (col, row), to read or change |
| `corners()` | every corner, row by row |
| `place(col, row)` | where the corner sits in the grid, 0 to 1 across and down; it never changes |
| `bounds()` | the box around the corners as the effects so far left them |

**`per_corner`** makes an effect from a rule for one corner, given its place in the grid. Most effects are one:

```cpp
// A flag: waves run away from the pole, and the slopes facing away are darker.
const neutrino::mesh_effect flutter = neutrino::per_corner(
    [phase = m_flag_phase](neutrino::uv_pos place, neutrino::vertex& corner) {
        const float wave = std::sin((place.u * 2.5f - phase) * 2.0f * std::numbers::pi_v <float>);
        corner.position.y += wave * 6.0f * place.u;             // still at the pole, most at the free end
        const auto shade = static_cast <std::uint8_t>(215 + 40 * wave);
        corner.color = corner.color * (static_cast <float>(shade) / 255.0f);   // multiply, keep the tint
    });
neutrino::draw_mesh(flag_rect, m_flag.address(0), {flutter}, {.grid = {20, 1}});
```

- **Change where a corner is** (`position`) to bend the shape.
- **Change what it shows** (`uv`) to bend the picture inside a still shape: a lens leaves every corner in place and points those near its centre at points nearer the centre, so the middle is magnified.
- **Multiply colours** rather than set them, so the tint and earlier effects stay.
- **The grid lives only during the call.** Keep nothing that points into it; copy out what you need.

---

## Effects on layers

A layer's [style](./layers.md#the-style) has `effects` and a `grid`: the whole layer is drawn through a mesh, after the flat settings place it. The engine lays the grid where the flat settings put the layer, runs the effects, and draws the layer through it — so a layer can wave, tilt in 3-D or bulge, with everything on it:

```cpp
void on_enter() override {
    style_of(m_world).effects = {std::ref(m_ripple)};       // the member, not a copy: changes show at once
}

void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    m_ripple.advance(dt);
    m_ripple.amplitude = std::max(0.0f, m_ripple.amplitude - 8.0f * dt.count());   // the ripple dies away
}
```

- **The grid is sized for the layer**: unset, `ceil(9 × sqrt(L / 128))` cells each way, 9 to 256, where L is the larger side of the layer's placed rectangle in render units. Set `grid` for a wave that wants more cells one way.
- **An effect that reaches past the layer stretches its edge pixels**, as with a picture.
- **Effects work in render units**, as in `draw_mesh`, whatever size the layer has of its own.
- **Effects on a layer change only how it shows.** The mouse is not mapped back through them: for a UI on a layer, only the flat fields (offset, scale, rotation) follow the pointer.

[Drawing tutorial, part 16](../../tutorial/drawing/16-layer-effects-and-transitions.md) wobbles a night lake under a still HUD and turns a board drawn once in 3-D, each through its layer's style.

---

## Next

- [Scenes, pictures and transitions](./scene-pictures-and-transitions.md): what happens to a scene's picture, and transitions between scenes.
- [Effects](../../howto/effects.md): shakes, flashes, glows, trails, ripples and more, with their code.
