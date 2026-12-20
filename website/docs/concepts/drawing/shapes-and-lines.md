---
title: Shapes and lines
description: Every shape the painter draws — points, lines, rectangles, circles, arrows and crosses; wide lines and polylines with gradients, ends and corners; curves; filled polygons; and triangles with a colour per corner — and the pixel rules behind them.
---

# Shapes and lines

The painter draws shapes in three families, from the simplest to the most general:

| Family | Header | For |
|---|---|---|
| **Primitives** | `<neutrino/video/painter/primitives.hh>` | bars, boxes, markers, debug drawing: one-pixel and thick lines, rectangles, circles, arrows, crosses |
| **Wide lines and fills** | `<neutrino/video/painter/draw_lines.hh>`, `draw_curves.hh` | lines of any width with gradients and shaped ends and corners, curves, filled polygons |
| **Triangles** | `<neutrino/video/painter/draw_geometry.hh>` | anything else: triangles with a colour at each corner, plain or textured |

All of them draw in render units into the current target, with the scene's [painter state](./painter.md#the-painter-state): its blend, clip and, for lines, its line style. [Drawing tutorial, part 1](../../tutorial/drawing/01-primitives-and-ui.md) draws a HUD from primitives, and [part 13](../../tutorial/drawing/13-lines-curves-and-fills.md) a board of lasers, gems and a Bézier beam.

---

## Primitives

```cpp
neutrino::draw_rect_fill(neutrino::rect{10, 10, 120, 20}, neutrino::colors::dark_gray);    // a bar's trough
neutrino::draw_rect_fill(neutrino::rect{12, 12, 80, 16}, neutrino::colors::forest_green);  // its fill
neutrino::draw_rect(neutrino::rect{10, 10, 120, 20}, neutrino::colors::white);             // its border
neutrino::draw_arrow(neutrino::point{50, 50}, neutrino::point{80, 20}, 8, 30.0f, 1.5f, neutrino::colors::orange);
neutrino::draw_cross(neutrino::point{50, 50}, 4, 1.0f, neutrino::colors::white);
```

| Call | Draws | Forms |
|---|---|---|
| `draw_point` | one pixel | `(x, y)`, `point`, `render_pos` |
| `draw_line` | a one-pixel line, in the line style | `(x1, y1, x2, y2)`, two `point`s, a `line`, two `render_pos` |
| `draw_line_aa` | an anti-aliased one-pixel line; its edge pixels blend themselves | as `draw_line` |
| `draw_line_thick` | a line `w` pixels wide | as `draw_line`, plus the width |
| `draw_line_dashed` | dashes of `dash` pixels, `gap` apart | two points or a `line`, plus the lengths |
| `draw_line_dotted` | a pixel every `spacing` pixels | two points or a `line`, plus the spacing |
| `draw_rect` | a rectangle's outline | `(x1, y1, x2, y2)` corners, a `rect`, a `render_rect` |
| `draw_rect_fill` | a filled rectangle | as `draw_rect` |
| `draw_circle` | a circle's outline | `(x, y, radius)`, a `circle`, a `render_pos` centre and a radius |
| `draw_circle_fill` | a filled disc | as `draw_circle` |
| `draw_arrow` | a line with a head: `head_size` long, `head_angle` degrees to each side, `thickness` wide | two points or a `line` |
| `draw_cross` | an X: two diagonals spanning a `size` × `size` square, `thickness` wide | a centre |

- **Every call has a form with a trailing `color`** that draws in it for this call only, and one without that draws in the draw colour.
- **`(x1, y1, x2, y2)` forms take two corners**; the `rect` forms take a position and a size.
- **`draw_line`, `draw_line_thick`, `draw_arrow` and `draw_cross` follow the [line style](./painter.md#the-line-style)**: solid, dashed or dotted. `draw_line_dashed` and `draw_line_dotted` dash one line regardless of it.
- **Circles are whole pixels**: their centre and radius are rounded, whatever the [pixel snap](./painter.md#coordinates). For smooth circles at fractions, fill an `ellipse` (below).
- **A `rect` is position and size**: `rect{x, y, w, h}`. `draw_rect_fill(rect{0, 0, 640, 360})` fills a 640 × 360 screen.

---

## Wide lines

`draw_line` and `draw_rect` have a second form that takes a `line_params`: how wide the line is, its colours across and along it, and its ends and corners. It is passed with each call, as `quad_params` is to `draw_picture`.

```cpp
struct line_params {
    float              width{1.0f};
    std::vector<color> width_gradient;    // from the left edge to the right
    std::vector<color> length_gradient;   // from the first pixel to the last
    line_end           ends{line_end::flat};          // flat, extended, round
    line_corner        corners{line_corner::sharp};   // sharp, cut, round
    float              cut_angle{29.0f};  // degrees: a sharp corner narrower than this is cut
};

void draw_line(const point& a, const point& b, const line_params& p);      // and render_pos a, b
void draw_polyline(std::span<const point> points, const line_params& p, closed shape = closed::no);
void draw_polyline(std::span<const render_pos> points, const line_params& p, closed shape = closed::no);
void draw_rect(const rect& r, const line_params& p);
```

```cpp
neutrino::line_params beam;
beam.width = 5.0f;
beam.width_gradient = {neutrino::color{255, 0, 0, 0}, neutrino::colors::red, neutrino::color{255, 0, 0, 0}};
beam.ends = neutrino::line_end::round;
neutrino::draw_line(neutrino::point{20, 40}, neutrino::point{300, 40}, beam);   // a glowing red beam
```

- **Points name pixels**, as in the one-pixel `draw_line`: the centre line runs through pixel centres, (x + 0.5, y + 0.5). Odd widths are crisp: a line 5 wide along row y covers rows y − 2 to y + 2.
- **Gradients are colours spread evenly**, interpolated between. One colour is a solid line. A colour given more than once holds over more of it: `{red, red, red, clear}` fades only in the last third. Given both gradients, they multiply per channel, so an alpha profile across and a colour ramp along make a glowing beam. Given neither, the line is in the draw colour.
- **`width_gradient` runs from the left edge to the right** as seen walking from the first point to the last; **`length_gradient`** over the whole length, and round a closed polyline back to its start.
- **Ends** (of an open line and of every dash): `flat` at the end pixels' outer edges; `extended`, square, half the width past the end points; `round`, a half disc.
- **Corners**: `sharp`, `cut` or `round`. A sharp corner narrower than `cut_angle` is cut, so narrow angles make no long spikes.
- **Blended once.** The pieces of a line never overlap at its corners, so a translucent line is equally translucent everywhere, except where it crosses itself, or turns sharply on a segment shorter than it is wide.
- **The line style applies.** Dashed, the polyline is cut into dashes counted along its whole length and round its corners, each dash with the line's ends; dotted, it is dots as wide as the line.
- **`draw_rect(r, p)`** draws through the border pixels `draw_rect(r)` draws, closed and clockwise, so its `width_gradient` runs from the outside in, and a wider line grows to both sides.
- **One call, one draw.** All its triangles, dashes included, reach the renderer together.
- A width that is not positive and finite, a `cut_angle` outside 0–180, or a point that is not finite throws.

---

## Curves

Curves are functions that **return points**. They draw nothing and need no scene: draw the points with `draw_polyline`, or fill them with `fill_polygon`. The header is `<neutrino/video/painter/draw_curves.hh>`.

| Function | The curve |
|---|---|
| `quadratic_bezier(p0, c, p1)` | from `p0` to `p1`, pulled towards `c` |
| `cubic_bezier(p0, c0, c1, p1)` | from `p0` to `p1`, leaving towards `c0` and arriving from `c1` |
| `catmull_rom(through, closed)` | a smooth curve through every point; centripetal, so close points make no loops |
| `arc(centre, radius, from_degrees, to_degrees)` | part of a circle, clockwise when `to_degrees` is the larger |
| `ellipse(centre, rx, ry)` | a closed ellipse, from its rightmost point clockwise; the first point not repeated |

```cpp
const auto path = neutrino::cubic_bezier(start, pull_a, pull_b, end);
neutrino::draw_polyline(path, glow);                                    // the curve as a wide line
neutrino::fill_polygon(neutrino::ellipse(neutrino::render_pos{160, 90}, 30, 12), neutrino::colors::gold);
```

- **Each takes a last `tolerance`** argument, `curve_tolerance` (0.25 px) by default: the furthest the straight pieces between the points stray from the true curve. A larger tolerance gives fewer points.
- **The points are in the space of the points given**: a curve through pixels draws through those pixels.
- **Angles are degrees clockwise from +x** on screen, as rotations are everywhere in neutrino.
- **An ellipse is always a simple polygon**, so it never fails `fill_polygon`. One too thin to keep three points — a radius of zero at the end of a squash — comes back as its long axis: two points, which fill nothing and outline a line.

A pie slice — a cooldown indicator — is an arc with the centre added. A full turn is a disc: the arc's last point would land on its first, and the polygon would fold over itself, which `fill_polygon` refuses:

```cpp
const neutrino::color shade{255, 255, 255, 120};
if (ready >= 1.0f) {
    neutrino::fill_polygon(neutrino::ellipse(centre, 20.0f, 20.0f), shade);
} else {
    std::vector <neutrino::render_pos> slice = neutrino::arc(centre, 20.0f, -90.0f, -90.0f + 360.0f * ready);
    slice.insert(slice.begin(), centre);
    neutrino::fill_polygon(slice, shade);                      // a sliver too thin to fill draws nothing
}
```

---

## Filled polygons

```cpp
void fill_polygon(std::span<const render_pos> points);                 // in the draw colour
void fill_polygon(std::span<const render_pos> points, const color& c);
// and the same two with whole-pixel point corners
```

- **Positions, not pixels.** A fill is continuous, like `draw_rect_fill`: the pixels whose centres lie inside are drawn, so a rectangle's four corners fill what `draw_rect_fill` fills. Lines run through pixel centres, so a disc filled round a line's point (x, y) is centred on (x + 0.5, y + 0.5).
- **Any simple polygon**, of either winding. A convex one is cut into a fan of triangles, any other by ear clipping; either way the triangles meet edge to edge, so the fill is blended once.
- **A polygon that is not simple throws**: an edge that crosses or touches another. Split such a shape into two calls. The edges are checked at every call, O(n²) in the corners; convex polygons skip the check.
- **Degenerate is nothing.** Fewer than three points, or all on one line, draw nothing. Points closer than a thousandth of a pixel count once.
- Under `pixel_snap::logical` the polygon is checked and cut as given, and only the corners of its triangles are rounded.

---

## Triangles

Under all of these is `draw_geometry`: triangles with a colour at each corner, interpolated across, untextured or showing an atlas picture or a texture.

```cpp
const std::array <neutrino::vertex, 3> tri{{
    {.position = {100, 20}, .color = neutrino::colors::red},
    {.position = {160, 120}, .color = neutrino::colors::green},
    {.position = {40, 120}, .color = neutrino::colors::blue},
}};
neutrino::draw_geometry(tri);                                   // a triangle shaded corner to corner
```

| Form | Shows |
|---|---|
| `draw_geometry(vertices)` | each triangle in its corners' colours; the draw colour is not read |
| `draw_geometry(vertices, picture)` | an atlas picture: uv 0–1 spans the picture, wherever its atlas put it |
| `draw_geometry(vertices, texture, wrap)` | a texture: a layer's, a scene's picture, one of the game's own; `uv_wrap::repeat` tiles it |

Each form also takes `indices`, three to a triangle, so shared corners are listed once.

- **A `vertex`** is a `render_pos`, a `color` and a `uv_pos` (0–1 across the picture or texture). Positions are continuous, as for fills.
- **Textured, the colour multiplies** the picture: white shows it as it is.
- **A picture's uv stays within 0–1**: outside, it would show its neighbours on the atlas page, so it throws. A texture's may leave it, and `wrap` says what shows.
- **A texture cannot be drawn into itself**: drawing a texture while it is bound — inside its `compose()` or `WITH_TARGET` — throws.
- A vertex count (or index count) that is not a multiple of three, an index out of range, or a position that is not finite throws.

For a picture bent by a grid of corners — waves, 3-D turns, lenses — `draw_mesh` builds the triangles for you: see [Meshes and effects](./meshes-and-effects.md).

:::note[The software renderer]
SDL's software renderer cuts every vertex to whole pixels before it draws. A gradient whose colours change between pixel edges, or a shape whose corners fall between them, then lands up to a pixel off, and neighbouring colours blend; GPU renderers keep the fractions and sample each pixel at its centre.
:::

---

## Next

- [Pictures and textures](./pictures-and-textures.md): atlas pictures, sprites, and textures you draw into.
- [Colour and blending](./colour-and-blending.md): the colours these calls take, and how they combine.
