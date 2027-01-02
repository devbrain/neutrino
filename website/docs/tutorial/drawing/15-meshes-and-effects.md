---
sidebar_position: 15
title: "Part 15: Meshes and Effects"
description: A flag waving on its pole, a card flipping over with shading, a lens over a map, heat haze over a desert road and a board turned in 3-D — each a picture or a texture drawn through a grid whose corners an effect moves, with draw_mesh, the built-in effects and per_corner.
---

# Part 15: Meshes and Effects

A flat picture is drawn as two triangles. Lay a grid over it instead and move the grid's corners, and the picture bends: a flag waves, a card turns over, a lens magnifies. In this part you draw five such pictures on one screen. Each is one call, `draw_mesh`. The effects are values the scene owns, and you can write your own as plain functions.

| Panel | What it shows | Engine API |
|---|---|---|
| A flag | Waves running away from the pole, darker on the slopes facing away | `per_corner`, a rule for one corner |
| A card | It turns over, shows its back, and its far side darkens | `rotate_3d` with `shade`, `advance` |
| A lens | A magnifying glass that follows the mouse over a map | `per_corner` changing what a corner shows, not where it is |
| Heat haze | The air over a desert road shimmers | `wave_horizontal` on part of a layer, in a compositor |
| A board | A brix-style board drawn once, then drawn every frame through an effect | `compose()`, `rotate_3d`, the skews, `perspective`, `pinch_punch`, `wave_vertical` |

The full source is `tutorials/drawing/15_meshes_and_effects.cc`. Everything it uses is described on the [Meshes and effects](../../concepts/drawing/meshes-and-effects.md) concept page.

---

## The theory

### A picture on a grid

The GPU draws a picture onto a rectangle as two triangles. Each corner says where it lands on the screen and which point of the picture it shows: its *uv*, from 0 to 1 across and down the picture. Inside a triangle the GPU spreads the picture evenly between the three corners. Move a corner and the picture follows, but only in straight lines. A triangle can stretch, slant and turn a picture; it can never bend one.

To bend a picture, lay a grid over the rectangle, two triangles to a cell, and move the corners one by one. Each cell is still straight, but a wave across 20 cells looks curved, the way a circle drawn with 20 sides looks round.

### Effects

An effect is a function of the whole grid. It can do three things to a corner:

- **move it**: a wave, a skew, a turn in 3-D;
- **recolour it**: a shade. The colour multiplies the picture, so white leaves it as it is and grey darkens it;
- **point it elsewhere**: change its uv, and the corner shows another part of the picture while staying where it is.

Effects run one after another, each on the grid the one before left. Neutrino has seven built in, and `per_corner` makes an effect from a rule for one corner. Any function of a `mesh_grid&` is an effect too.

### Turning in 3-D

Turn a card about its vertical axis by an angle *a*. A point *x* from its middle goes to *x* cos *a* across and *x* sin *a* away from you. Seen from a distance *E*, a point *z* further away looks *E* / (*E* + *z*) as large, so the far edge shrinks and the near one grows. That is perspective.

The grid's corners land exactly where perspective puts them. Inside each cell, though, the GPU still spreads the picture evenly, where true perspective would squeeze the far part. The picture bends a little along each cell's diagonal, and the bend shrinks with the square of the cell size. The default grid of 9 × 9 cells is the fewest with which a 128-pixel picture, turned any way, is less than half a pixel off: too little to see. A bigger picture needs more cells.

Past 90° you see the card's back, mirrored. A card flip draws its back picture there instead.

### A lens

A magnifying glass leaves every corner where it is and points those near its centre at points nearer the centre:

uv = c + (uv − c) · s, with s = 1/m + (1 − 1/m) · (d/r)²

Here *c* is the centre, *d* a corner's distance from it, *r* the lens' radius and *m* its power. At the centre *s* is 1/*m*, so the picture shows *m* times as large. At the rim *s* is 1, the same as outside, so the lens has no edge except the ring drawn round it.

---

## The mechanics

### Step 1: A flag, with a rule for one corner

`per_corner` turns a rule for one corner into an effect. The rule gets the corner's place in the grid, 0 to 1 across (`u`) and down (`v`), and the corner itself to change:

```cpp
void draw_flag() const {
    // ... the pole ...
    const neutrino::mesh_effect flutter = neutrino::per_corner(
        [phase = m_flag_phase](neutrino::uv_pos place, neutrino::vertex& corner) {
            const float swing = tau * (1.2f * place.u - phase);
            corner.position.y += 8.0f * place.u * std::sin(swing);
            corner.color = darker(corner.color, 1.0f - 0.3f * place.u * (1.0f + std::cos(swing)) / 2.0f);
        });
    draw_traced(flag_place, m_art.flag(), {flutter}, {.grid = {20, 1}});
}
```

`draw_traced` is `draw_mesh`, plus the grid lines G shows; [Step 6](#step-6-seeing-the-grid) builds it. Each corner moves up and down along a sine of its place across. The movement is `place.u` times as large, so the edge at the pole stays still. As `m_flag_phase` grows, the waves run away from the pole. The colour darkens the slopes that face away. The grid is 20 cells across and one down, because the wave runs across only.

The flag is an atlas picture, painted in code pixel by pixel, as [part 14](./14-ui-panel.md) paints its tiles. A picture never shows its neighbours on the atlas page, however far an effect points a corner.

### Step 2: A card flip

`rotate_3d` turns the grid by `roll` in its plane, then `yaw` about the vertical axis (above 0 the right side goes away), then `pitch` about the horizontal axis (above 0 the top goes away). It then projects from `perspective` times the shape's larger side away. `shade` darkens the corners that went away.

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
    // ...
    m_flip.advance(dt);
    // ...
}
// ...
void draw_card() const {
    // ... its shadow ...
    const bool back = m_flip.yaw > 90.0f && m_flip.yaw < 270.0f;
    neutrino::rotate_3d turn = m_flip;
    if (back) {
        turn.yaw -= 180.0f;
    }
    draw_traced(card_place, back ? m_art.card_back() : m_art.card_front(), {turn});
}
// ...
neutrino::rotate_3d m_flip{.pitch = 10.0f, .yaw_speed = 60.0f, .shade = 0.6f};
```

`advance(dt)` adds `yaw_speed` × `dt`, 60 degrees a second, to `yaw`, and keeps it within 0–360. The scene owns its effects. They are members, `fixed_update()` moves them, and `render()` draws them, so a paused scene's effects stand still (Space). They are values, too: `{turn}` gives `draw_mesh` a copy. Past 90° the card draws its back picture with a copy of the turn, 180° less. The outline is the same, and the back reads the right way round instead of mirrored.

### Step 3: A lens, changing what the corners show

The lens does not move a corner. It changes the corner's `uv`:

```cpp
const neutrino::mesh_effect lens = neutrino::per_corner(
    [cu, cv](neutrino::uv_pos place, neutrino::vertex& corner) {
        const float dx = (place.u - cu) * map_place.w;   // render units
        const float dy = (place.v - cv) * map_place.h;
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d >= lens_radius) {
            return;
        }
        const float s = 1.0f / lens_power + (1.0f - 1.0f / lens_power) * (d / lens_radius) * (d / lens_radius);
        corner.uv = {cu + (corner.uv.u - cu) * s, cv + (corner.uv.v - cv) * s};
    });
draw_traced(map_place, m_art.map(), {lens}, {.grid = {48, 32}});
```

`cu` and `cv` are the lens' centre as a fraction of the map: from the mouse while it is over the map, otherwise from a slow loop, and kept a radius inside the map so the ring stays on it. The distance is measured in render units, so the lens stays round on a map that isn't square. The grid is fine, 48 × 32, because the lens bends the picture in both directions.

### Step 4: Heat haze, over part of a layer

The desert is an on-demand layer of its own size, 292 × 128 pixels, drawn once. The scene's compositor draws it into its panel. It then draws the band round the horizon again, from the layer's texture, through a `wave_horizontal`:

```cpp
meshes_scene()
    : m_back(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_desert(declare_layer({.size = desert_size, .redraw = neutrino::redraw_mode::on_demand})),
      m_front(declare_layer()) {
    set_compositor([this](neutrino::composition& c) {
        c.draw_layer(m_back);
        c.draw_layer(m_desert, {.destination = neutrino::to_render_rect(desert_place)});
        if (m_haze_on) {
            draw_haze(c);
        }
        c.draw_layer(m_front);
    });
}
// ...
void draw_haze(neutrino::composition& c) const {
    const neutrino::texture* desert = c.texture(m_desert);
    if (desert == nullptr) {
        return;
    }
    const render_rect band{static_cast <float>(desert_place.x + haze_band.x),
                           static_cast <float>(desert_place.y + haze_band.y),
                           static_cast <float>(haze_band.w), static_cast <float>(haze_band.h)};
    neutrino::painter_state clipped = neutrino::get_painter_state();
    clipped.clip = desert_place;
    const auto scope = neutrino::scoped_state(clipped);
    draw_traced(band, *desert, {m_haze}, {.grid = {1, haze_band.h}, .source = haze_band});
}
```

`desert_place`, the panel's place, is a `rect` of whole render units, the type the clip takes. A destination is a `render_rect`, of floats, so `to_render_rect` turns the place into one. `band` is `haze_band`, the rows that shimmer, moved to where the desert is drawn. `.source` picks the band out of the texture, in the texture's own pixels. The layer has a size of its own, 292 × 128, and the compositor draws it at that size, so one of its pixels is one render unit. The grid is one cell across and one pixel high per row, and `wave_horizontal` moves each row sideways: 1.5 units, 6 waves down the band, running at 1.5 waves a second (`m_haze.advance(dt)`). A row moved away from an edge of the picture leaves a gap, and the desert drawn whole underneath fills it. The clip keeps a row moved the other way inside the picture. H turns the haze off.

[Part 10](./10-reflection-and-haze.md) made the same haze from strips 2 render units high, each shifted a whole unit. A mesh shifts each row by a fraction and blends between rows, so the shimmer is smooth.

### Step 5: A board drawn once, turned every frame

The board is drawn once into a texture with `compose()`, as [part 4](./04-render-textures.md) bakes its drone. It is drawn again only if the GPU loses it. The drawing is `brix_board::draw`, in `tutorials/drawing/common/brix_board.hh`, which [part 16](./16-layer-effects-and-transitions.md) draws too:

```cpp
void on_enter() override {
    // The board, drawn once into its texture, and again only if the GPU loses it.
    m_board = neutrino::texture::create(neutrino::dim{brix_board::pixels, brix_board::pixels},
                                        neutrino::texture_access::target);
    if (m_board) {
        m_board->compose(brix_board::draw);
        m_board->on_lost([](neutrino::texture& t) { t.compose(brix_board::draw); });
    }
}
```

Every frame it is drawn through one of five effects, chosen with keys 1 to 5:

```cpp
switch (m_board_effect) {
    case board_effect::turn: draw_traced(board_place, *m_board, {m_turn}); break;
    case board_effect::skew: draw_traced(board_place, *m_board, {m_skew_h, m_skew_v}); break;
    case board_effect::narrow: draw_traced(board_place, *m_board, {m_narrow}); break;
    case board_effect::pinch: draw_traced(board_place, *m_board, {m_pinch}); break;
    case board_effect::wave: draw_traced(board_place, *m_board, {m_ripple}); break;
}
```

| Key | Effect | What it does to the board |
|---|---|---|
| 1 | `rotate_3d` | tilts it, yaw and pitch swinging, the far side shaded |
| 2 | `skew_horizontal`, `skew_vertical` | slants it both ways about its middle, clockwise for a positive angle |
| 3 | `perspective` | narrows the top row, as a road running away |
| 4 | `pinch_punch` | bulges its middle out, then pinches it in |
| 5 | `wave_vertical` | moves its columns up and down along a sine |

`fixed_update()` sets the fields that swing (`m_turn.yaw = 35.0f * swing(0.8)`, where `swing(rate)` is the sine of `rate` times the scene's time) and advances the ones with a speed. Nothing is read back from the GPU: the board stays a texture, drawn through a different grid each frame.

### Step 6: Seeing the grid

G shows the grid of every mesh as the effects left it. That is one more effect, added last, that changes nothing and keeps a copy of the corners:

```cpp
template<typename Source>
void draw_traced(const render_rect& dst, const Source& source,
                 std::initializer_list <neutrino::mesh_effect> effects,
                 const neutrino::mesh_params& params = {}) const {
    if (!m_show_grid) {
        neutrino::draw_mesh(dst, source, effects, params);
        return;
    }
    std::vector <neutrino::mesh_effect> traced(effects);
    std::vector <neutrino::vertex> corners;
    int cols = 0;
    traced.emplace_back([&corners, &cols](neutrino::mesh_grid& grid) {
        corners.assign(grid.corners().begin(), grid.corners().end());
        cols = grid.cols();
    });
    neutrino::draw_mesh(dst, source, traced, params);
    draw_grid_lines(corners, cols);
}
```

`draw_mesh` takes its effects as a list, `{a, b}`, or as a span: here a vector. The grid exists only during the call, so the effect copies its corners out. `draw_grid_lines` then draws each row and each column with `draw_polyline`.

---

## The engine side

What one `draw_mesh` call does:

- **It checks first.** There must be a scene. The rectangle must be finite, its far edges too, and the grid 1 to 256 cells each way. No effect may be empty. A texture's wrap must be known, and the texture must not be the one being drawn into. The source part must lie inside the source and have an area. All this happens before any effect runs. After the effects, every corner must be finite. A failed check throws.
- **It lays the grid** over the rectangle: corners spread evenly, the source spread across them, every corner's colour the `tint`. Each effect is then called once, in order, with the whole grid.
- **A picture is clamped per pixel.** A triangle whose corners point outside the picture is cut along the picture's edge before its points are clamped. So a picture reaching past its edge stretches its edge pixels, and a neighbour on the atlas page never shows. A texture follows `wrap` instead: `repeat` tiles it.
- **The triangles go to `draw_geometry`**, through the painter's state, blend, clip and snapping. Each triangle has corners of its own, so SDL's software renderer never takes two of them for a rectangle copy. A call with no effects is a single copy, the way `draw_texture` draws.
- **The effects work in render pixels and degrees.** Anchors (`pinch_punch`'s centre, `rotate_3d`'s pivot) are measured on the shape's box as the effects before left it. The waves are laid on the grid, not on the shape. A default-made effect changes nothing. Each effect checks its own fields when it runs.

:::note[The software renderer]
SDL's software renderer cuts every vertex to whole pixels before it draws, so a mesh with fine cells looks a little ragged there. GPU renderers keep the fractions. The headless tests run on the software renderer.
:::

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 15
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 15` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| 1 – 5 | The board's effect: turn, skews, perspective, pinch, wave |
| G | Show every mesh's grid |
| H | The haze on and off |
| Space | Pause: the effects stand still |
| Mouse | Over the map, moves the lens |
| Escape | Back to the cards |

---

## Summary

- `draw_mesh(dst, source, {effects}, {.grid, .source})` draws an atlas picture or a texture through a grid of corners that effects change; with no effects it is one copy.
- A corner has a position, a colour and a uv. Moving corners bends the picture, colouring them shades it, and changing their uv changes what they show.
- The built-in effects are `wave_horizontal`, `wave_vertical`, `skew_horizontal`, `skew_vertical`, `perspective`, `pinch_punch` and `rotate_3d`. `per_corner` turns a rule for one corner into an effect, and any function of a `mesh_grid&` is one too.
- Effects are values the scene owns: `fixed_update()` changes them or calls `advance(dt)`, and `render()` draws them.
- A triangle shows its part of the picture evenly, so a turned picture bends slightly along each cell's diagonal. The default 9 × 9 grid keeps that under half a pixel for a 128-pixel picture.
- A layer's texture, or one made with `compose()`, can be drawn through a mesh in a compositor or in `render()`, without reading anything back.

Back to the **[Drawing Tutorial overview](./index.md)**, on to **[Part 16: Layer Effects and Transitions](./16-layer-effects-and-transitions.md)**, or to the **[Meshes and effects](../../concepts/drawing/meshes-and-effects.md)** concept page for the full reference.
