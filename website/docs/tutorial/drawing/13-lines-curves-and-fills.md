---
sidebar_position: 13
title: "Part 13: Lines, Curves and Fills"
description: A brix-style board drawn with wide lines, curves and polygon fills — each pulsing laser one draw_line, the cursor one draw_rect, gems from fill_polygon, and a Bézier beam you bend with the mouse.
---

# Part 13: Lines, Curves and Fills

brix, the puzzle game these pictures come from, drew each of its lasers as five one-pixel lines side by side, and its cursor as three rectangles one inside another. In this part you draw the same board with the painter's geometry. Each laser is one `draw_line`, including a diagonal one brix could not draw. The cursor is one `draw_rect`, the gems are filled polygons, and a curved beam bends as you drag its points.

| Picture | brix drew it as | Here it is |
|---|---|---|
| A pulsing laser, along a row, a column or a diagonal | five one-pixel lines | one `draw_line` five pixels wide, its `width_gradient` brix's five alphas |
| The cursor | three one-pixel rectangles | one `draw_rect` three pixels wide |
| Gems: diamond, octagon, hexagon, star, cross, pearl | tiles from an atlas | `fill_polygon`, the pearls from `ellipse()` |
| A curved beam | — | `cubic_bezier()` drawn with `draw_polyline`, round ends, coloured along its length |

The full source is `tutorials/drawing/13_lines_curves_and_fills.cc`. Everything it uses is described on the [Shapes and lines](../../concepts/drawing/shapes-and-lines.md) concept page.

---

## The theory

### Everything is triangles

A GPU draws triangles. A pixel is drawn when its centre lies inside one. When two triangles share an edge, a centre exactly on that edge goes to one of them by the *top-left rule*, so no pixel is left out and none is drawn twice.

![A quad on a pixel grid, cut into two triangles along a diagonal through pixel centres. The pixels each triangle draws are shaded; the centres on the shared edge go to the right-hand triangle only.](../../../static/img/tutorial/drawing/fill-rule.svg)

Two things follow, and the rest of this part leans on both.

- **Corners are positions; line points are pixels.** A fill's corners are positions: (1, 1) is the top-left corner of pixel (1, 1), so a rectangle's four corners fill exactly what `draw_rect_fill` fills. A line's points name pixels, as they always have for `draw_line`: its centre runs through pixel centres, (x + 0.5, y + 0.5). That is why a line of width 5 along row y covers rows y − 2 … y + 2, exactly the rows brix's five lines covered.
- **Blended once.** Triangles that meet edge to edge never draw a pixel twice, so a translucent shape built from many of them is equally translucent everywhere — as long as its pieces never overlap. Every shape the painter builds keeps to that.

### A wide line is a strip

Along each segment of a line the painter lays a quad, the centre line moved half the width to either side, cut into two triangles. A `width_gradient` of n colours cuts the quad into n − 1 bands across it. Each band's corners carry their colours and the GPU blends between them. Colours are spread evenly, so to hold one colour over a whole pixel instead of blending it into the next, give it twice:

![Two rows of five pixels across a line five pixels wide. With five gradient colours the pixel centres fall between different colours and blend; with each colour given twice, every centre lies between two equal stops and takes that colour exactly.](../../../static/img/tutorial/drawing/held-gradient.svg)

A `length_gradient` works the same way along the line, from its first pixel to its last. Given both, they multiply. An alpha profile across the line and a colour ramp along it make a glowing beam.

### Ends and corners

![Three lines five pixels wide with flat, extended and round ends, and three polylines with sharp, cut and round corners. Each segment is a quad; round ends and corner wedges are separate pieces that touch the quads without overlapping.](../../../static/img/tutorial/drawing/ends-and-corners.svg)

An open line's **ends** are `flat` (at the end pixels' outer edges, covering them as `draw_line` does), `extended` (half the width past the end points) or `round` (a half disc round each end point).

Two quads that simply overlapped at a **corner** would draw the overlap twice, and a translucent line would show a dark knot there. Instead each segment ends square at the corner on its outer side, and a wedge fills the gap between them: `sharp` runs to the point where the outer sides meet, `cut` cuts it off flat, and `round` follows an arc. On the inner side the two quads meet on the corner's bisector. A sharp corner narrower than `cut_angle` (29° by default) is drawn cut, so a narrow turn makes no long spike.

### Flattening

Curves are drawn as straight pieces. A curve function returns the points of a polyline that strays no further from the true curve than its `tolerance`, 0.25 px by default, finer than a pixel. It uses only as many points as the tolerance needs.

![A cubic Bézier curve with its control polygon, flattened into six straight pieces whose points lie on the curve; a mark shows the furthest any piece strays.](../../../static/img/tutorial/drawing/flattening.svg)

The points are just points. Draw them with `draw_polyline`, or fill them with `fill_polygon`, as the tutorial does with its pearls.

### Filling: fans and ears

![A convex hexagon cut into a fan of four triangles from its first corner, and an arrow cut into five triangles by ear clipping, numbered in the order they are cut off.](../../../static/img/tutorial/drawing/fans-and-ears.svg)

`fill_polygon` takes the corners of any *simple* polygon, one whose edges meet only at their shared corners, in either winding:

- A **convex** polygon is cut into a fan from its first corner.
- Any other is cut by **ear clipping**. It cuts off a convex corner whose triangle holds no other corner, then repeats until one triangle remains.

Either way the triangles meet edge to edge, so a translucent fill is blended once. A polygon whose edges cross has no single inside, so `fill_polygon` throws. Split such a shape into two calls.

---

## The mechanics

### Step 1: A laser in one call

brix's `draw_laser()` drew five lines, one per alpha. The core is opaque, and the other four pulse with `beam_func`, which rises from 0 to a peak and back over each pulse:

```cpp
// brix's draw_laser(), its horizontal case, shortened
SDL_Color colors[5] = {
    {255, 0, 0, beam_func(128, seq)},
    {255, 0, 0, beam_func(200, seq)},
    {255, 0, 0, 255},
    {255, 0, 0, beam_func(200, seq)},
    {255, 0, 0, beam_func(128, seq)},
};
for (int y = y1; y <= y2; y++) {   // the five rows round the beam's row
    s.y = static_cast<float>(y);
    e.y = static_cast<float>(y);
    m_board.draw_line(s, e, colors[k++]);
}
```

The tutorial keeps the five colours and draws them as one line five pixels wide:

```cpp
[[nodiscard]] std::array <color, 5> beam_colours(float t) {
    const color outer{255, 0, 0, pulse(128, t)};
    const color inner{255, 0, 0, pulse(200, t)};
    const color core{255, 0, 0, 255};
    return {outer, inner, core, inner, outer};
}

/// One laser, one call: a line five pixels wide whose width_gradient is the five colours.
void draw_beam(const laser& l, float t) {
    const auto colours = beam_colours(t);
    neutrino::line_params p;
    p.width = 5.0f;
    p.width_gradient = each_twice(colours);
    neutrino::draw_line(l.from, l.to, p);
}
```

`pulse()` is brix's `beam_func`, with the pulse's place `t`, 0 to 1, in place of brix's `seq`, 0 to 100. Width 5 covers the same five rows. Each colour given twice holds over its own row, as the diagram above shows. On a GPU renderer the line matches brix's five lines pixel for pixel; [the engine side](#the-engine-side) says why the software renderer differs.

The line is also one draw, where brix made five. The `width_gradient` runs from the line's left edge to its right as you walk from its first point to its last. This profile is symmetric, so direction does not matter here.

### Step 2: The diagonal

brix moved its five lines across x for a vertical laser, and across y for any other:

```cpp
void draw_beam_brix_way(const laser& l, float t) {
    const auto colours = beam_colours(t);
    const bool vertical = l.from.x == l.to.x;
    for (int k = 0; k < 5; ++k) {
        const int dx = vertical ? k - 2 : 0;
        const int dy = vertical ? 0 : k - 2;
        neutrino::draw_line(point{l.from.x + dx, l.from.y + dy}, point{l.to.x + dx, l.to.y + dy},
                            colours[static_cast <std::size_t>(k)]);
    }
}
```

A diagonal laser drawn that way is a stack of five lines, five pixels tall but only about 3.5 pixels across, with stepped edges. `draw_line` measures the width across the line itself, so the diagonal laser is the same call as the others:

```cpp
constexpr std::array lasers{
    laser{tile_centre(0, 2), tile_centre(7, 2), 1.1f, 0.0f}, // along a row
    laser{tile_centre(5, 0), tile_centre(5, 7), 1.4f, 0.3f}, // down a column
    laser{tile_centre(0, 7), tile_centre(7, 0), 0.9f, 0.6f}, // across the diagonal
};
```

Press **B** to swap in brix's way for the lasers and the cursor. The row and the column look the same; the diagonal goes thin.

### Step 3: The cursor

brix drew three one-pixel rectangles round the tile: one a pixel outside it, the tile's own border, and one a pixel inside. `draw_rect` with `line_params` draws along the border pixels `draw_rect(r)` draws, and a wider line grows to both sides. Width 3 therefore covers all three rectangles, with the `width_gradient` running from the outside in:

```cpp
void draw_cursor(const rect& r, color base, float t) {
    const auto colours = cursor_colours(base, t);
    neutrino::line_params p;
    p.width = 3.0f;
    p.width_gradient = each_twice(colours);
    neutrino::draw_rect(r, p);
}
```

The outer and inner rectangles pulse half a beat apart, so the frame seems to breathe. **Space** turns it white, brix's colour for a selected tile.

### Step 4: Gems

Each gem is a list of corners. `ring()` makes regular polygons and stars, alternating two radii:

```cpp
[[nodiscard]] shape ring(render_pos c, int n, float r_even, float r_odd) {
    shape out;
    out.reserve(static_cast <std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const float angle = 6.28318531f * static_cast <float>(i) / static_cast <float>(n) - 1.57079633f;
        const float r = i % 2 == 0 ? r_even : r_odd;
        out.push_back({c.x + r * std::cos(angle), c.y + r * std::sin(angle)});
    }
    return out;
}

// ... in gem_shape(g, c, tolerance):
case gem::sapphire:
    return ring(c, 6, 13.0f, 13.0f);
case gem::topaz:
    return ring(c, 10, 14.0f, 6.0f);
// ...
case gem::pearl:
    return neutrino::ellipse(c, 11.0f, 11.0f, tolerance);
```

The sapphire is a hexagon, convex, so it is filled as a fan; the topaz is a star of ten corners, cut by ear clipping. The ruby (a diamond) and the emerald (an octagon) are written out corner by corner. The amethyst is a cross of twelve corners. Each gem is three fills: a translucent shadow, the body, and a smaller, lighter copy as its shine. Scaling a simple polygon keeps it simple:

```cpp
void draw_gem(gem g, render_pos c, float tolerance) {
    const shape body = gem_shape(g, c, tolerance);
    const gem_look& look = looks[static_cast <std::size_t>(g)];
    neutrino::fill_polygon(scaled(body, c, 1.0f, {2.0f, 2.0f}), color{0, 0, 0, 110});
    neutrino::fill_polygon(body, look.body);
    neutrino::fill_polygon(scaled(body, c, 0.4f, {-3.0f, -3.0f}), look.shine);
}
```

The shadow is translucent black, and the star's shadow is cut into eight triangles. It still darkens every pixel by the same amount, because the triangles never overlap.

The gems are centred where the lasers run. A line's point names a pixel, and a fill's corner is a position, so the tutorial converts one to the other at the pixel's centre:

```cpp
[[nodiscard]] render_pos centre_of(point p) {
    return {static_cast <float>(p.x) + 0.5f, static_cast <float>(p.y) + 0.5f};
}
```

The lasers' emitters are two filled ellipses each, a dark disc with a red core, centred the same way.

### Step 5: A Bézier beam

The panel on the right draws `cubic_bezier()`'s points as one wide line. A `width_gradient` fades it at its edges and a `length_gradient` colours it from blue to gold, and the two multiply. Its ends and corners are round:

```cpp
const std::vector <render_pos> curve = neutrino::cubic_bezier(p0, c0, c1, p1, tolerance());
// ... the control polygon ...
neutrino::line_params beam;
beam.width = 9.0f;
beam.ends = neutrino::line_end::round;
beam.corners = neutrino::line_corner::round;
beam.width_gradient = {color{255, 255, 255, 40}, color{255, 255, 255, 255}, color{255, 255, 255, 40}};
beam.length_gradient = {neutrino::colors::deep_sky_blue, neutrino::colors::orchid,
                        neutrino::colors::gold};
neutrino::draw_polyline(curve, beam);
```

The control polygon is dashed. The pattern is the scene's `line_style`, which applies to wide lines as to one-pixel ones, and `scoped_state()` puts the old style back when the block ends:

```cpp
{
    const auto state = neutrino::scoped_state();
    neutrino::set_line_style(neutrino::line_style::dashed(4.0f, 4.0f));
    neutrino::line_params guide;
    guide.width_gradient = {text_dim};
    neutrino::draw_polyline(std::span <const render_pos>(m_bezier), guide);
}
```

Drag any of the four points with the mouse. The panel's caption counts the points the curve came back as.

- **T** switches every curve on screen to a tolerance of 6 px: the Bézier, the pearls and the emitters. The Bézier drops to a handful of pieces, and its round corners keep it smooth where they meet. The pearls become diamonds: at that tolerance an ellipse this small is just the four ends of its axes.
- **P** marks each point the Bézier returned.

---

## The engine side

What one call does:

- **Lines.** `draw_line`, `draw_polyline` and `draw_rect` check `line_params`: the width positive and finite, `cut_angle` within 0–180, the ends and corners real enumerators, every point finite. They throw otherwise. Points closer than a thousandth of a pixel count once. Under `pixel_snap::logical` the points are rounded before the line is built, so its width stays exact.
- **Building the triangles.** The painter builds the strip, its bands, ends and corner wedges as a list of vertices with their colours and a list of indices. Under a dashed or dotted `line_style` it cuts the dashes first, counting along the whole polyline and across its corners. The whole line then goes to the renderer as one indexed geometry draw, dashes included.
- **The software renderer's rectangle shortcut.** SDL's software renderer takes two triangles in a row that share two corners and form a one-colour rectangle for a rectangle. It fills that rectangle with blending forced on, whatever the painter's blend mode. The painter never lets two triangles in a row share two corners, so a line under `blend_mode::add` stays additive.
- **Curves** come from euler's geometry module (`euler/geometry/flatten.hh`). The points lie on the curve, and their number follows from a bound on how sharply it bends, so the tolerance holds along every piece. A curve is cut into at most 65 536 pieces, so a huge one comes out coarser rather than unbounded. An ellipse is always a simple polygon: one too thin to keep three points (a radius of zero, say, at the end of a squash animation) comes back as its long axis, two points, which fill nothing.
- **Fills.** `fill_polygon` drops repeated points and draws nothing for fewer than three, or all on one line. A convex polygon goes straight to a fan. Any other is checked for crossing edges (O(n²) in the corners) and cut by euler's ear clipping (`euler/geometry/polygon.hh`). The triangles have no *T-junctions*, where a corner lies on another triangle's edge, because rounding could open those into one-pixel cracks. Under `pixel_snap::logical` only the triangles' corners are rounded, after the cut, so rounding can never make a valid polygon fail.
- **In the world.** This part draws in render positions, but `draw_line`, `draw_polyline` and `draw_rect` with `line_params`, and `fill_polygon`, also take `world_pos` points (`draw_rect` a `world_bounds`) and go through the scene's [camera](../../concepts/drawing/camera.md). A line runs through the centres of the world pixels it joins, and its flat ends reach the outer edges of the end pixels. Its width and the line style's lengths are in world pixels, times the zoom and at least one render pixel. A polygon's corners land where the camera puts them. A world form throws when no camera is set. The curve functions take and return render positions only.

:::note[The software renderer]
SDL's software renderer cuts every vertex to whole pixels before it draws. The laser's ten gradient stops sit at 0, 0.56, 1.11 … px across the line. On a GPU renderer each pixel centre falls between two equal stops, and the laser matches brix's five lines exactly. On the software renderer the stops land on whole pixels, and each pixel blends two neighbouring colours. You get the software renderer headless, or when SDL is told to use it (`SDL_RENDER_DRIVER=software`).
:::

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 13
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 13` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| Arrows | Move the cursor |
| Space | Select the tile under it |
| B | Draw the lasers and the cursor brix's way (five lines, three rectangles) |
| T | Draw every curve at a tolerance of 6 px |
| P | Show the Bézier's points |
| Mouse | Drag the Bézier's four points |
| Escape | Back to the cards |

---

## Summary

- Everything is triangles: a pixel is drawn when its centre is inside one, and triangles that meet edge to edge draw each pixel once.
- A line's points are pixels and its centre runs through their centres; a fill's corners are positions. Convert at the pixel centre, (x + 0.5, y + 0.5).
- `line_params` makes a line wide: an odd width is crisp, gradients run across and along it, and ends and corners never overlap, so a translucent line is blended once. A colour given twice holds over its pixel.
- One `draw_line`, `draw_polyline` or `draw_rect` is one draw, however many pieces and dashes it has.
- Curve functions return points within a tolerance; draw them with `draw_polyline` or fill them with `fill_polygon`.
- `fill_polygon` fills any simple polygon, convex or not, in either winding.

Back to the **[Drawing Tutorial overview](./index.md)**, on to **[Part 14: A UI Panel](./14-ui-panel.md)**, or to the **[Shapes and lines](../../concepts/drawing/shapes-and-lines.md)** concept page for the full reference.
