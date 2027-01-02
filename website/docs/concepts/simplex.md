---
sidebar_position: 8
title: Simplex
description: The one-class application — a screen of pixels drawn on the CPU, 256 colours from a live palette or true colour, and one update a frame.
---

# Simplex

`neutrino::simplex::application` is a whole program in one class. It is for short programs: an
experiment, a demo effect, a cellular automaton, a lesson. The program draws the way a BGI or
DOS VGA program drew: on one screen of pixels, in 256 colours from a palette, with calls that
write pixels. Its lifecycle is olcPixelGameEngine's: `on_create()` once, `on_update()` every
frame, `on_destroy()` at the end.

A complete program:

```cpp
#include <algorithm>
#include <neutrino/simplex/entry_point.hh>

class bounce final : public neutrino::simplex::application {
public:
    bool on_update(float dt, const neutrino::input_snapshot& input) override {
        if (input.pressed(neutrino::key::escape)) {
            return false;                          // the program ends
        }
        m_x += m_speed * dt;
        if (m_x < 0.0f || m_x > 310.0f) {
            m_x = std::clamp(m_x, 0.0f, 310.0f);
            m_speed = -m_speed;
        }
        clear();                                   // the pixels stay: clear for a fresh frame
        const int x = static_cast<int>(m_x);
        draw_rect_fill(x, 95, x + 9, 104, 14);     // palette entry 14: yellow
        draw_text(8, 8, "Escape quits", neutrino::colors::white);
        return true;
    }

private:
    float m_x = 0.0f;
    float m_speed = 80.0f;
};

SIMPLEX_MAIN(bounce, 320, 200, "Bounce", 3.0f)
```

The [Simplex tutorials](../tutorial/simplex/index.md) build two such programs: a starfield and
an oldschool intro.

## Simplex or scenes

A scene-based game is a `neutrino::application` with [scenes](./scenes.md) drawn through the
painter. A Simplex program is one class:

| | Scene-based application | Simplex |
|---|---|---|
| The program | An `application` subclass and its `base_scene` subclasses | One `simplex::application` subclass |
| The entry point | `NEUTRINO_MAIN(app)` | `SIMPLEX_MAIN(app, width, height, title[, scale])` |
| The settings | `application_config` | Setters, called in the constructor or by `SIMPLEX_MAIN` |
| The update | `fixed_update(dt, input)`, zero or more times a frame, with a constant `dt` | `on_update(dt, input)`, once a frame, with the seconds measured since the previous frame |
| The drawing | `render()`, through the painter, every frame | The class's own drawing members, onto a screen whose pixels stay |
| The colours | `color` | A palette entry 0–255, or a `color` |

The engine's painter is refused inside the callbacks. A call of `neutrino::draw_line()`,
`draw_texture()` or any other painter call there throws `std::runtime_error`, saying to call
the application's drawing instead, and the exception ends the program as a failure. The
application's members have the painter's names (`draw_line()`, `draw_rect()`, `draw_text()`,
...), so inside the class an unqualified call of one of them draws on the screen.

The rest of the engine serves a Simplex program as it serves any other:

- [Input](./input.md): `on_update()` gets the frame's `input_snapshot`. An `action` or a
  `global_action` can be a member of the class; a global action fires before `on_update()` and
  takes its press out of that frame's snapshot.
- [The window](./window-and-pointer.md): `toggle_fullscreen()`, `set_window_title()` and the
  other window calls work in the callbacks.
- `arguments()`: the command line after the program's name, from `on_create()` on; empty
  before startup.

## Starting: `SIMPLEX_MAIN` and the settings

Include `<neutrino/simplex/entry_point.hh>` in exactly one source file, and use `SIMPLEX_MAIN`
there. It defines SDL's application callbacks; SDL's main header, which it includes, gives the
program its `main()`.

`SIMPLEX_MAIN(AppClass, width_px, height_px, title[, scale])` default-constructs the class, then
hands its settings to the setters: `set_canvas_size(width_px, height_px)`, `set_title(title)`
and, when given, `set_scale(scale)`. They run after the constructor, so they win over what it
set; a scale left out keeps the constructor's, or the default, 1.

The setters are for before startup: the constructor, or `SIMPLEX_MAIN`. A call once startup has
begun fails (ENFORCE).

| Setter | Default | Sets |
|---|---|---|
| `set_canvas_size(w, h)` | none: required | The screen's size in pixels. Startup fails without it. A size that is not positive throws `std::invalid_argument`. |
| `set_title(title)` | empty | The window's title |
| `set_scale(scale)` | 1 | The window's size at startup, as a multiple of the canvas size (fractional window points are truncated). A scale that is not finite and positive throws `std::invalid_argument`. |
| `set_fullscreen(on)` | windowed | Open the window fullscreen. While the program runs, `neutrino::toggle_fullscreen()` switches it. |
| `set_vsync(on)` | on | Present in step with the display, so a frame never tears |
| `set_palette(pal)` | `vga_palette()` | The palette (see [the screen](#the-screen)) |
| `set_true_color(on = true)` | off | A true colour screen in place of the 256-colour one |

`canvas_size()` gives the size set, `{0, 0}` until it is set. The window can be resized; the
canvas keeps its size and is shown scaled by a whole number, with bars around it.

A program that needs more settings than `SIMPLEX_MAIN` gives makes them in its constructor:

```cpp
class cga_demo final : public neutrino::simplex::application {
public:
    cga_demo() {
        set_palette(neutrino::cga_palette(neutrino::cga_set::cyan_magenta_white, true));
        set_fullscreen(true);
    }

    bool on_update(float, const neutrino::input_snapshot& input) override {
        draw_circle_fill(160, 100, 40, 1);         // entry 1 of the four: light cyan
        return !input.pressed(neutrino::key::escape);
    }
};

SIMPLEX_MAIN(cga_demo, 320, 200, "CGA", 3.0f)
```

`SIMPLEX_MAIN` makes the class and applies its settings inside SDL's start-up callback: a
constructor or a setter that throws is logged, and the program ends as a failure.

## The callbacks

| Callback | Runs | Its result |
|---|---|---|
| `on_create()` | Once, before the first update; the screen is there to draw on | `false` fails startup. Default: `true`. |
| `on_update(dt, input)` | Once a frame. It must be overridden. | `false` ends the program with no further update |
| `on_close_requested()` | When the window's close button, or the system, asks the program to quit | `true` quits, `false` goes on running. Default: `true`. |
| `on_destroy()` | Once at the end, if `on_create()` was entered | None |

`dt` is the seconds since the previous frame, as measured: it is not clamped, so a stall (a
dragged window, a debugger) gives one long frame. Cap it where a long frame must not move
things far. `input` is the frame's snapshot: an edge (`pressed`, `released`) shows in the one
frame it happened in, and the reference is valid only during the call.

An exception from `on_update()` or `on_close_requested()` stops the program, and it is
reported as a failure. One from `on_destroy()` is logged, and the shutdown goes on.

## The screen

The screen is a canvas of pixels on the CPU, the engine's
[canvas](./drawing/canvas.md), which the application holds and shows every frame. By default
each pixel is a byte, an entry of a palette of 256 colours, as on a VGA in mode 13h; the
palette is the one the VGA BIOS sets (`vga_palette()`). With `set_true_color()` each pixel is a
colour.

The pixels stay between frames until the program changes them. A program that draws its whole
picture every frame starts it with `clear()`; one that changes little draws only what changes.
The pixels go up to the GPU only in a frame that drew on them, and a palette change needs no
upload. After a render device reset the screen comes back as it was; a lost device ends the
program.

The drawing calls, the palette calls and the pixel modes serve from `on_create()` on, until
`on_destroy()` returns; a call outside that fails (ENFORCE).

### A palette entry or a colour

Every drawing call that takes a colour takes it as a number 0–255, a palette entry, or as a
`color`: `4` or `neutrino::colors::red`. A number can be any integer type but `bool`, or an
unscoped enum, so BGI's `enum COLORS { BLACK, BLUE, ... }` works as it is. A number outside
0–255 throws `std::invalid_argument`.

| | 256-colour screen (the default) | True colour screen |
|---|---|---|
| A number | Written as it is | Draws the palette's colour of that entry |
| A `color` | Stored as the palette's nearest entry | Written as it is |

`set_palette(pal)` gives the palette at startup: `pal`'s colours are entries 0 up, and the
entries past its end are black. `ega_palette()`, `cga_palette(...)` and `vga_palette()` are
the PC's own; `palette_builder` makes one of your own (see
[Palettes](./drawing/canvas.md#palettes)). A palette that is invalid, empty or has more
than 256 colours throws `std::invalid_argument`. On a true colour screen the palette gives the colours
of the numbers.

### The palette while the program runs

```cpp
set_palette_color(16, neutrino::color{255, 60, 40, 255});  // entry 16 becomes this red
const neutrino::color c = get_palette_color(16);           // the entry's colour, as set
cycle_palette(64, 255);                                     // entries 64-255 turn one step
fade_palette(neutrino::colors::black, 128);                 // shown half way to black
```

On a 256-colour screen a palette change recolours what is already on the screen at the next
frame, with no pixel drawn again. That is how DOS and Amiga demos ran their effects: colour
cycling turns a range of entries round, and a copper bar is a row drawn in an entry of its own,
recoloured each frame. On a true colour screen the pixels are colours, so a change affects
only what numbers draw from then on.

- `cycle_palette(first, last, steps = 1)` turns entries `first` to `last` round: 1 moves the
  colour of `first` to `first + 1`, and that of `last` to `first`; a negative `steps` turns the
  other way.
- `fade_palette(to, amount)` shows the palette mixed with `to`: 0 shows it as set, 255 shows
  every entry as `to`. Only what is shown changes: the colours drawn are still matched against
  the palette as set, and the other palette calls work on it. It fades a 256-colour screen
  only (ENFORCE).
- The entries named are 0–255, and `first` is not past `last` (ENFORCE).

### Reading pixels

`get_pixel(x, y)` gives a pixel's colour: on a 256-colour screen, its entry's colour as set,
without a `fade_palette()`. Outside the screen it is transparent black. `get_index(x, y)` gives
a pixel's palette entry, 0 outside the screen; it reads a 256-colour screen only (ENFORCE).
Both also take a `point`.

### The drawing calls

| Calls | Draw |
|---|---|
| `clear(c = 0)` | Every pixel `c`, as it is: the pixel modes do not apply |
| `draw_point` | One pixel |
| `draw_line`, `draw_line_aa`, `draw_line_thick` | A line: one pixel wide, anti-aliased, or `w` pixels wide with round ends |
| `draw_line_dashed`, `draw_line_dotted` | A line of dashes `dash` pixels long, `gap` apart, or of dots `spacing` apart |
| `draw_arrow`, `draw_cross` | A line with an arrowhead at its end; an X centred on a point |
| `draw_rect`, `draw_rect_fill` | A rectangle's outline, or the rectangle filled |
| `draw_circle`, `draw_circle_fill` | A circle's outline, or the circle filled |
| `draw_triangle`, `draw_triangle_fill` | A triangle's outline, or the triangle filled |
| `draw_polyline` | Lines through points, closed with `closed::yes` |
| `fill_polygon` | A polygon, filled |
| `draw_text` | Text in the built-in font |
| `draw_image` | A picture |

Each shape takes whole numbers (`draw_line(x1, y1, x2, y2, c)`) or the engine's geometry types
(`point`, `line`, `rect`, `circle`). Drawing is clipped to the screen. A rectangle given by
numbers runs from its first corner up to its second, whose own column and row are not drawn
(`draw_rect_fill(0, 0, 4, 4, c)` fills 4 × 4 pixels, not BGI's 5 × 5), as the engine's
`draw_rect` does; float positions round to the nearest pixel; a shape's fill covers its
outline. An anti-aliased line blends a colour with
the pixels under it by how much it covers them (on a 256-colour screen the results are stored
as the nearest entries), and writes a palette entry where it covers a pixel at least half.

`fill_polygon()` is the painter's continuous fill: its points are positions, not pixels, the
pixels whose centres lie inside are drawn, and its outline is not part of it, so two polygons
that share an edge share no pixel. Either winding works. It throws for a point that is not
finite and for a polygon whose edges cross or touch. Curves and ellipses come from the
painter's point functions in `<neutrino/video/painter/draw_curves.hh>`:

```cpp
using neutrino::render_pos;
draw_polyline(neutrino::cubic_bezier(render_pos{20, 180}, render_pos{80, 20},
                                     render_pos{240, 20}, render_pos{300, 180}), 14);
fill_polygon(neutrino::ellipse(render_pos{160, 100}, 60.0f, 30.0f), 4);
```

### Text

`draw_text(x, y, text, c, scale = 1)` writes `text` in the built-in 8×8 font, the CGA's
(code page 437), its first letter's top-left corner at (`x`, `y`). There is no other font, and
no setting for it. Each font pixel is a square of `scale` × `scale` screen pixels, so a letter
is 8 × `scale` pixels wide. The text is UTF-8; a character the font lacks shows as `?`, and
`'\n'` starts a new line. `scale` is at least 1 (ENFORCE).

```cpp
draw_text(8, 8, "SCORE 1200", 15);                   // entry 15: white
draw_text(88, 92, "GAME OVER", 4, 2);                // red, 16 x 16 letters
```

### Pictures

`draw_image(x, y, img)` draws an `image` (from `load_image()`, or made with an
`image_builder`) with its top-left corner at (`x`, `y`), each pixel in its colour under the
pixel modes, as olcPixelGameEngine's `DrawSprite`. Its colour key is left out. Under the
default mode a translucent pixel is written as it is, alpha and all; the alpha test or `blend`
makes its alpha show.

On a 256-colour screen an indexed picture whose palette begins the screen's, as it was at
startup or as it is now, keeps its entries, so art drawn in cycling entries cycles however
often it is drawn; of the pixel modes, only the alpha test and the draw function apply to it.
Other pictures take the nearest entries.

### Pixel modes

The pixel modes are olcPixelGameEngine's. They apply to the shapes, the text and the pictures
drawn in a colour; a palette entry drawn on a 256-colour screen is written as it is, and
`clear()` fills as it is. A mode lasts until it is changed: one set in `on_create()` holds in
every `on_update()`.

| Call | Does | olcPixelGameEngine |
|---|---|---|
| `set_blend_mode(mode)` | How a colour drawn mixes with the pixel under it: `blend_mode::none` (the default), `blend`, `add`, `mul` or `mod` | `NORMAL` is `none`, `ALPHA` is `blend` |
| `set_alpha_test(on)` | Leaves out the pixels of a colour whose alpha is below 255 | `MASK` |
| `set_draw_alpha(alpha)` | Scales the alpha of what is drawn by `alpha` out of 255 | `SetPixelBlend` |
| `set_draw_function(f)` | Each pixel drawn is the colour `f(x, y, drawn, under)` makes, in place of the blend mode; an empty function goes back to the blend mode | `CUSTOM` |

```cpp
set_blend_mode(neutrino::blend_mode::blend);
draw_rect_fill(0, 150, 320, 200, neutrino::color{0, 0, 0, 160});   // a dark veil
set_blend_mode(neutrino::blend_mode::none);
```

## Input and the pointer

The snapshot `on_update()` gets is the engine's, described on the [input page](./input.md).
Simplex has no substeps: each `on_update()` sees the edges of its own frame.

`input.pointer().render` is in the screen's coordinates: the pixel under the pointer is
(`int(render.x)`, `int(render.y)`), whatever the window's size and scale. Check `on_screen`
first. Over the bars around the canvas the position lies outside it, so check the bounds too:

```cpp
const neutrino::pointer_state& p = input.pointer();
const auto [w, h] = canvas_size();
if (p.on_screen && p.render.x >= 0.0f && p.render.y >= 0.0f
    && p.render.x < static_cast<float>(w) && p.render.y < static_cast<float>(h)
    && input.held(neutrino::mouse_button::left)) {
    draw_point(static_cast<int>(p.render.x), static_cast<int>(p.render.y), 15);
}
```

The pixels stay, so this paints.

## Closing

`on_close_requested()` is asked when the window's close button, or the system, asks the
program to quit: SDL's quit request, which a SIGINT or a SIGTERM also sends. It is asked
between `on_create()` and the end, not after `on_update()` returned `false`. Return `true` to
quit, `false` to go on running. Draw in `on_update()`, not here:

```cpp
bool on_close_requested() override {
    if (m_asking) {
        return true;                  // asked twice: quit
    }
    m_asking = true;                  // on_update() shows "Close again to quit"
    return false;
}
```

`on_destroy()` runs once the program ends, however it ends, if `on_create()` was entered.

## Next

- [The Simplex tutorials](../tutorial/simplex/index.md): a starfield, and an intro with a
  plasma, copper bars and a scroller, all done with the palette.
- [The canvas and palettes](./drawing/canvas.md#palettes): the canvas the screen is, and how
  palettes are made.
- [Input](./input.md): the snapshot, actions and global actions.
