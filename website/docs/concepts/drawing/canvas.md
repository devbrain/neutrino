---
title: The canvas and palettes
description: A picture of pixels on the CPU — indexed_canvas with a palette of 256 colours, or rgba_canvas — drawn with its own members and pixel modes, written row by row with WITH_PIXELS, drawn on by the painter's shapes with WITH_TARGET, and shown with present(); when to choose it; and palettes — load_palette, from_vga6, the EGA, CGA and VGA palettes, palette_builder, colour cycling and fades.
---

# The canvas and palettes

A **canvas** is a picture of pixels on the CPU that the program draws on itself, as a DOS program drew into video memory. What is drawn on it stays until the program draws over it; `present()` shows it on the GPU, in each frame's `render()`. A canvas comes in two kinds (`<neutrino/video/canvas.hh>`):

- An **`indexed_canvas`** holds a byte for each pixel: an entry of its **palette** of 256 colours. Changing the palette recolours everything drawn, with no pixel drawn again: the colour cycling, fades and copper bars of DOS games and demos.
- An **`rgba_canvas`** holds a colour for each pixel.

```cpp
#include <neutrino/video/canvas.hh>

class game_over_scene final : public neutrino::base_scene {
  public:
    void on_enter() override {
        m_screen.clear(1);                                                    // entry 1: blue in the VGA palette
        m_screen.draw_rect(8, 8, 312, 192, 15);                               // entry 15: white
        m_screen.draw_text(124, 96, "GAME OVER", neutrino::colors::yellow);   // the entry nearest yellow
    }

    void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}

    void render() override {
        m_screen.present();                                                   // drawn once, shown every frame
    }

  private:
    neutrino::indexed_canvas m_screen = neutrino::indexed_canvas::create(neutrino::dim{320, 200});
};
```

A canvas is not a scene's *scene canvas*, the GPU picture its layers are composited into ([The compositor](./compositor.md)). A [Simplex](../simplex.md#the-screen) program's screen is a canvas, drawn through the application's own members.

---

## Making a canvas

| Call | Makes |
|---|---|
| `indexed_canvas::create(size)` | an indexed canvas with the standard VGA palette (`vga_palette()`), every pixel entry 0 |
| `indexed_canvas::create(size, pal)` | an indexed canvas whose entries from 0 up are `pal`'s colours, and the entries past its end black; every pixel entry 0 |
| `rgba_canvas::create(size)` | an RGBA canvas, opaque black |

- **A canvas is move-only**, as a [texture](./pictures-and-textures.md#textures) is, and its pixels go with it. Unlike `texture::create`, `create` returns the canvas itself, not an `std::optional`: a size that is not positive, or a palette that is empty or has more than 256 colours, throws `std::invalid_argument`.
- **It has no empty state.** Make it where it is declared, as above, or keep it in a `std::optional` when its size is known only later. A call on a canvas moved from fails.
- **Its texture is made at its first `present()`**, so a scene can hold a canvas as a plain member.
- `size()` gives its size. A canvas is for the main thread only, and every call throws what SDL refuses.

---

## Drawing with its members

A canvas draws with members of its own, in call order, clipped to the canvas. They draw at any time — in `on_enter()`, in `fixed_update()`, in `render()`, before any scene exists — and what they draw shows at the next `present()`.

| Members | Draw |
|---|---|
| `clear()`, `clear(c)` | every pixel: entry 0 on an indexed canvas and opaque black on an RGBA one, or `c` |
| `draw_point`; `get_pixel`, `get_index` | one pixel; reading one back |
| `draw_line`, `draw_line_aa`, `draw_line_thick`, `draw_line_dashed`, `draw_line_dotted`, `draw_arrow`, `draw_cross`, `draw_polyline` | lines: plain, anti-aliased, wide with round ends, dashed, dotted, with a head, crossed, and through points |
| `draw_rect`, `draw_rect_fill`, `draw_circle`, `draw_circle_fill`, `draw_triangle`, `draw_triangle_fill`, `fill_polygon` | shapes, outlined or filled |
| `draw_text(x, y, text, c, scale)` | UTF-8 text in the built-in 8 × 8 font of the CGA (code page 437), each font pixel a square of `scale` × `scale` pixels; a character the font lacks shows as `?`, and `'\n'` starts a new line |
| `draw_image(x, y, img)` | an `image`, its top-left corner at the point |

**Colours on an indexed canvas.** Its members take a number or a colour. A number 0–255 is a palette entry and is written as it is; a colour is stored as the entry nearest it in the palette. An unscoped enum is a number too, so a program can name its entries as Turbo C's `<graphics.h>` did:

```cpp
enum COLORS { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHTGRAY };

m_screen.draw_circle_fill(160, 100, 40, RED);                  // entry 4
m_screen.draw_line(0, 199, 319, 0, neutrino::colors::orange);  // the entry nearest orange
```

A number outside 0–255 throws; a `bool`, a floating-point number or a scoped enum does not compile. An RGBA canvas takes colours only. `get_pixel` gives a pixel's colour (on an indexed canvas, the colour of its entry) and `get_index` an indexed canvas's entry; outside the canvas they give transparent black and 0.

**Which pixels a shape covers.**

- A rectangle given by two corners runs from the first up to the second, whose own column and row are not drawn: `draw_rect_fill(0, 0, 4, 4, c)` fills 4 × 4 pixels, as the painter's `draw_rect(x1, y1, x2, y2)` does. A `rect` covers its width and height.
- A shape's fill covers its outline: `draw_circle_fill` draws every pixel `draw_circle` draws.
- Positions in floats — the `render_pos` form of `draw_polyline` — round to the nearest pixel.
- `fill_polygon` is the painter's continuous fill instead: its corners are positions, not pixels, and a pixel is drawn when its centre lies inside, so the outline is not part of it. It takes either winding; a point that is not finite, or a polygon whose edges cross or touch, throws.
- Curves and ellipses are the painter's [curve points](./shapes-and-lines.md#curves), drawn through or filled:

```cpp
m_screen.draw_polyline(neutrino::cubic_bezier({10, 190}, {80, 20}, {240, 20}, {310, 190}), 14);
m_screen.fill_polygon(neutrino::ellipse({160, 100}, 60.0f, 30.0f), neutrino::colors::gray);
```

- `draw_line_aa` covers the two pixels nearest each step of the line, each by how near it is. A colour is blended by that cover with what is under it (on an indexed canvas, stored as the nearest entries); an entry is written where a pixel is covered at least half.

### Pixel modes

Four settings decide how a colour the members draw meets the pixel under it. They are the pixel modes of olcPixelGameEngine:

| Call | Does | Default |
|---|---|---|
| `set_blend_mode(m)` | `blend_mode::none` writes the colour as it is; `blend` mixes it in by its alpha; `add`, `mul` and `mod` combine as the [blend modes](./colour-and-blending.md#blend-modes) do | `none` |
| `set_alpha_test(on)` | leaves out the pixels of a colour whose alpha is below 255 | off |
| `set_draw_alpha(a)` | scales the alpha of what is drawn by `a` out of 255 | 255 |
| `set_draw_function(f)` | makes each pixel the colour `f(x, y, drawn, under)` returns, in place of the blend mode; an empty function goes back to the blend mode | none |

```cpp
m_screen.set_blend_mode(neutrino::blend_mode::blend);
m_screen.draw_circle_fill(160, 100, 50, neutrino::color{255, 0, 0, 96});     // a translucent glow
m_screen.set_blend_mode(neutrino::blend_mode::none);

// A stipple: every other pixel keeps what is under it.
m_screen.set_draw_function([](int x, int y, const neutrino::color& drawn, const neutrino::color& under) {
    return (x + y) % 2 == 0 ? drawn : under;
});
m_screen.draw_rect_fill(neutrino::rect{40, 40, 80, 60}, neutrino::colors::gray);
m_screen.set_draw_function({});                                              // back to the blend mode
```

The modes are the canvas's own state: they stay until they are changed, and apply to its shapes, its text and the pictures it draws in colour. A palette entry drawn on an indexed canvas is written as it is, `clear()` fills as it is, and the painter's calls on a canvas read the painter state instead.

### Pictures

`draw_image` draws an `image` as the shapes are drawn, each pixel in its colour, under the pixel modes; the picture's colour key is left out. Under the default mode a translucent pixel is written as it is, its alpha too: turn on the alpha test to cut a sprite out, or `blend_mode::blend` to mix its edges in.

On an indexed canvas, an indexed picture made for the canvas's palette — its palette the beginning of the canvas's, as `create()` or `set_palette()` gave it or as it is now — keeps its entries. Art drawn for a cycling palette then cycles with it, however often it is drawn. Of the pixel modes, only the alpha test and the draw function apply to its entries. Any other picture takes the nearest entries.

---

## Writing pixels: `WITH_PIXELS`

A loop that sets every pixel itself — a fire, a plasma, a software renderer's frame — locks the pixels and writes them row by row:

```cpp
// A fire: a random bottom row, and each pixel above it the average of four pixels below it,
// a little cooler. Entry 0 is cold, 255 the hottest.
void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {
    WITH_PIXELS(m_fire, px) {
        const auto w = static_cast <std::size_t>(px.width());
        const int h = px.height();
        for (std::uint8_t& entry : px.row(h - 1)) {
            entry = m_coin(m_rng) ? 255 : 0;
        }
        for (int y = 0; y < h - 1; ++y) {
            const auto row = px.row(y);
            const auto below = px.row(y + 1);
            const auto further = px.row(std::min(y + 2, h - 1));
            for (std::size_t x = 0; x < w; ++x) {
                const int sum = below[(x + w - 1) % w] + below[x] + below[(x + 1) % w] + further[x];
                row[x] = static_cast <std::uint8_t>(std::max(0, sum / 4 - 1));
            }
        }
    }
}

void render() override {
    m_fire.present();
}
```

The fire steps in `fixed_update()`, at the simulation's fixed rate, so it burns at one speed on any display; `render()` only shows it.

- **A row of an indexed canvas holds entries**, a `std::uint8_t` each. A row of an RGBA canvas holds `std::uint32_t` RGBA8888 values, as `to_rgba32(colour)` packs them:

```cpp
WITH_PIXELS(m_sky, px) {                                      // an rgba_canvas
    for (int y = 0; y < px.height(); ++y) {
        const auto blue = static_cast <std::uint8_t>(64 + y * 191 / (px.height() - 1));
        std::ranges::fill(px.row(y), neutrino::to_rgba32(neutrino::color{0, 0, blue}));
    }
}
```

- **Rows may be padded**: index through `row(y)`, `width()` and `height()`. `row` does not check `y`.
- **What is written shows at the next `present()`** after the block; `present()` fails while the pixels are locked.
- `WITH_PIXELS(canvas, px)` is `lock()` as a block. `lock()` returns the `canvas_lock` itself, move-only, for writing spread over several calls; on a temporary canvas it does not compile. The lock keeps the pixels alive: a canvas destroyed or assigned meanwhile leaves it writing to pixels no canvas shows any more.
- `WITH_PIXELS` also locks a [streaming texture](./pictures-and-textures.md#streaming-pixels-from-the-cpu). Do not put a semicolon after `WITH_PIXELS(...)` or `WITH_TARGET(...)`: the scope would end before the block.

---

## The painter on a canvas: `WITH_TARGET`

A canvas is also a target for the [painter](./painter.md). Inside `WITH_TARGET(canvas)`, the painter's shapes (`primitives.hh`), its lines and fills (`draw_lines.hh`) and `clear()` draw on the canvas's pixels, on the CPU:

```cpp
// A helper that draws on whatever is bound: a layer, a texture or a canvas.
void draw_route(std::span <const neutrino::render_pos> route) {
    WITH_STATE() {
        neutrino::set_draw_color(neutrino::colors::yellow);
        neutrino::set_line_style(neutrino::line_style::dashed(6, 3));
        neutrino::draw_polyline(route, {.width = 3.0f, .ends = neutrino::line_end::round});
    }
}

void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {
    WITH_TARGET(m_map, 0) {                        // cleared to entry 0, then the painter draws on it
        draw_route(m_route);
        neutrino::draw_circle_fill(neutrino::render_pos{40.0f, 30.0f}, 5.0f, neutrino::colors::red);
    }
}
```

- **Render space is the canvas's pixels**, and so is the camera's view: a draw at a `world_pos` lands where the camera shows it on a screen of the canvas's size.
- **The painter state applies, not the pixel modes**: its draw colour, blend, line style, clip and pixel snapping. The painter draws in colours, and an indexed canvas stores each as the nearest entry; entries are for the members.
- **The pixels match a GPU target's.** Rectangles, triangles, polygons and wide lines cover the pixels they would cover on a texture of the canvas's size; points, one-pixel lines and circles are CPU forms of the same shapes.
- **Refused inside**: a line whose colour changes (a gradient), and what only a GPU target takes — textures, pictures, text, sprites, `draw_geometry`, meshes, layers and `present()`. Each throws, naming the call.
- **`clear()`** makes an RGBA canvas transparent and an indexed one entry 0; `clear(c)` fills with `c` as it is, with no blend or clip. `WITH_TARGET(canvas, c)` fills the canvas first as its member `clear(c)` does, so on an indexed canvas `c` may be an entry.
- **A texture bound inside takes the draws**: a `WITH_TARGET(texture)` within the block draws on the texture, and the canvas takes the draws again after it.
- **The members draw as ever**, under their own modes. What either draws shows at the next `present()`.
- **`bind()` is the scope form**, for drawing spread over several calls. Its `canvas_target_scope` is movable, ends once (at the end of its life, or at `end()`), and keeps the pixels alive as a lock does. Scopes end in the reverse order they began, and before the application quits; a scope assigned one begun inside it takes over that one's canvas.
- **The calls inside are painter calls**, and need a current scene as every painter call does ([When you can draw](./painter.md#when-you-can-draw)); `bind()` needs a running application.

The two ways to draw suit different code. The members are the DOS way: entries, pixel modes, at any time. The painter's calls share drawing code between the canvas and the GPU targets, and bring wide lines with ends and corners, line styles, the clip and the camera.

---

## Showing a canvas: `present()`

`present()` shows the canvas on the GPU target bound now:

```cpp
void render() override {
    m_screen.present();                                          // over the whole target
    m_radar.present(neutrino::rect{480, 8, 152, 152});           // stretched onto a rectangle
}
```

- **`present()` covers the whole target**: its render size, the logical size under a logical presentation. `present(rect)` stretches the canvas onto a rectangle in render units. Either way each canvas pixel is a block of target pixels, never mixed with its neighbours.
- **It is a painter call**, as `draw_texture` is: in a scene, onto the current target — a layer, a bound texture, the scene's picture — under the painter's blend and clip, not the canvas's pixel modes. An RGBA canvas's transparent pixels show what is under them.
- **An unchanged canvas is not uploaded.** The pixels go up to the GPU at a `present()` only when they were drawn on, cleared or locked since the last one; a palette change shows with no upload at all.
- **A device reset needs nothing from the program**: the pixels are on the CPU, and the next `present()` uploads them again. A canvas needs no restorer ([When the GPU loses textures](./pictures-and-textures.md#when-the-gpu-loses-textures)).
- **It fails** inside `WITH_TARGET(canvas)` and while the pixels are locked.
- **To tint, turn or bend a canvas**, present it into a target texture and draw that:

```cpp
WITH_TARGET(*m_frame) {                                          // a target texture
    m_screen.present();
}
neutrino::draw_texture(*m_frame, neutrino::rect{0, 0, 640, 400}, {.rotation_degrees = 5.0f});
```

---

## A canvas, a streaming texture or a layer

| The picture | Use |
|---|---|
| pixels the program computes or draws on the CPU and keeps: a fire, a plasma, a voxel landscape, a software renderer, a game drawn the DOS way | a canvas |
| 256 colours whose palette changes: cycling, fades, copper bars | an `indexed_canvas` |
| RGBA pixels the program already holds in a buffer of its own and replaces whole: a video frame, an emulator's screen | a [streaming texture](./pictures-and-textures.md#streaming-pixels-from-the-cpu), filled with `update()` |
| drawn on the GPU with the whole painter: pictures, text, sprites, meshes | a [layer](./layers.md), or a [target texture](./pictures-and-textures.md#drawing-into-a-texture) |

A canvas keeps its pixels where the program can read them: `get_pixel` answers at once, where reading a texture back waits for the GPU. Every pixel it draws is CPU work, though: keep a canvas at the resolution its look needs — 320 × 200 for a DOS look — and let `present()` stretch it.

---

## Palettes

A `neutrino::palette` (`<neutrino/video/image/palette.hh>`) is a colour table of up to 256 entries: the palette of an indexed canvas, and of an indexed `image`. It is move-only; `size()` gives the number of entries and `get_color(i)` one of them. The engine makes the palettes of the PC's display adapters, and reads the ones games shipped:

| Call | Gives |
|---|---|
| `vga_palette()` | the 256 colours the VGA BIOS sets for mode 13h: the 16 EGA colours, a grey ramp at 16–31, nine runs of 24 hues at 32–247, and black at 248–255. An `indexed_canvas` starts with it |
| `ega_palette()` | the EGA's 16 default colours, which are also the CGA's 16 text colours: black, blue, green, cyan, red, magenta, brown, light grey, then the bright eight from dark grey to white |
| `cga_palette(set, bright, background)` | the CGA's 4-colour graphics mode: entry 0 the background, one of the 16 EGA colours by its index (black unless given; 16 or more throws); entries 1–3 the colours of `cga_set::green_red_brown`, `cyan_magenta_white` or `cyan_red_white`, the bright ones when `bright` is true |
| `load_palette(bytes, encoding)` | a headerless table of R, G, B triples, as DOS games stored their palettes: `palette_encoding::vga6` for 6-bit channels (0–63) as the VGA's DAC took them, scaled to 0–255, or `rgb8` for 8-bit ones |

Each call makes a new palette, every entry opaque. `load_palette` throws for a table that is empty, not a multiple of three bytes, or longer than 256 entries, and for a `vga6` channel above 63. Read the bytes with the [file layer](../game-files.md#the-file-layer).

```cpp
// The palette of a DOS game's 768-byte .pal file: 256 entries of 6-bit channels.
neutrino::palette pal = neutrino::load_palette(pal_bytes, neutrino::palette_encoding::vga6);

// A CGA screen: bright cyan, magenta and white on black.
neutrino::indexed_canvas cga = neutrino::indexed_canvas::create(
    neutrino::dim{320, 200}, neutrino::cga_palette(neutrino::cga_set::cyan_magenta_white, true));
```

`from_vga6(r, g, b)` is one colour given as a DOS program wrote a DAC register, three channels of 0–63, scaled as `vga6` scales them; a channel above 63 throws:

```cpp
// Entries 64-127: black to red, as a DOS program wrote the DAC.
for (int i = 0; i < 64; ++i) {
    m_screen.set_palette_color(64 + i, neutrino::from_vga6(static_cast <std::uint8_t>(i), 0, 0));
}
```

### Building a palette

`palette_builder` (`<neutrino/video/image/palette_builder.hh>`) builds a palette of a size fixed at the start, 1 to 256 entries, every entry opaque black until it is written:

```cpp
// A fire's palette: black, through dark red, orange and yellow, to white.
neutrino::palette fire_palette() {
    neutrino::palette_builder b(256);
    b.ramp({{0, neutrino::colors::black},
            {80, neutrino::color{160, 0, 0}},
            {150, neutrino::colors::orange},
            {210, neutrino::colors::yellow},
            {255, neutrino::colors::white}});
    return std::move(b).build();
}

// A game's palette, from parts.
neutrino::palette game_palette() {
    neutrino::palette_builder b(256);
    b.place(0, neutrino::ega_palette());                                   // 0-15: the EGA's colours
    b.ramp(16, 31, neutrino::colors::black, neutrino::colors::white);      // 16-31: a grey ramp
    b.set(255, neutrino::colors::magenta);                                 // 255: a marker colour
    return std::move(b).build();
}
```

| Call | Writes |
|---|---|
| `set(i, c)` | entry `i` |
| `set(first, colours)` | a run of entries from `first`, one for each colour of a span |
| `ramp(first, last, from, to)` | a gradient from `from` at `first` to `to` at `last`, each channel (alpha too) stepped evenly |
| `ramp({stops})` | a gradient through several `palette_stop`s, `{entry, colour}` in order of entry: a ramp from each stop to the next. A jump in colour is two stops on neighbouring entries |
| `place(first, bank)` | every colour of another palette, from `first` on: the 16 EGA colours inside a 256-colour palette |
| `load(first, bytes, encoding)` | raw triples from `first` on, as `load_palette` reads them |
| `std::move(b).build()` | the palette |

Writes go in any order, and a later one replaces an earlier one. An entry outside the palette, a run that does not fit, or stops out of order throw. `size()` gives the number of entries. The builder is move-only and is used up by `build()`.

### Palette effects on an indexed canvas

An indexed canvas keeps a palette of its own of 256 entries. Its pixels are entries, so a palette change recolours all of them at once, at the next `present()`, with no pixel drawn and nothing uploaded:

| Call | Does |
|---|---|
| `set_palette(pal)` | `pal`'s colours become entries 0 up, the entries past its end black |
| `set_palette_color(i, c)` | entry `i` becomes `c` |
| `get_palette_color(i)` | the colour of entry `i`, as set |
| `cycle_palette(first, last, steps)` | turns entries `first` to `last` round by `steps` (1 unless given): 1 moves the colour of `first` to `first + 1`, and that of `last` to `first`; a negative `steps` turns the other way |
| `fade_palette(to, amount)` | shows the palette mixed with the colour `to`: 0 shows it as set, 255 every entry as `to`. The fade stays until the next `fade_palette` |

```cpp
void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
    m_time += dt.count();
    m_screen.cycle_palette(64, 255);                          // the plasma flows, an entry a step
    const auto glow = static_cast <std::uint8_t>(std::lround(127.5f + 127.5f * std::sin(m_time * 3.0f)));
    m_screen.set_palette_color(16, neutrino::color{glow, 0, 64});   // a row of a copper bar pulses
    const float shown = std::min(m_time, 1.0f);               // in from black over the first second
    m_screen.fade_palette(neutrino::colors::black, static_cast <std::uint8_t>(std::lround((1.0f - shown) * 255.0f)));
}
```

- **The canvas keeps its own copy.** `create(size, pal)` and `set_palette(pal)` copy `pal`'s colours: a change to `pal` afterwards does not reach the canvas; its palette calls do.
- **A colour is matched once, when it is drawn**: it is stored as the entry nearest it in the palette as set, whatever the fade. The pixel keeps that entry when the palette changes later, and cycles and fades with the rest.
- **Only what is shown fades.** `get_pixel`, `get_palette_color` and the matching of colours drawn all use the palette as set.
- **Share out the 256 entries**: a range that cycles, entries recoloured each frame, entries that stay, each part of the picture drawn in its own. [An oldschool intro](../../tutorial/simplex/02-intro.md) (`tutorials/simplex/02_intro/intro.cc`) works this way: its plasma is drawn once and flows by turning its entries, each row of its copper strips is an entry of its own, and only the scroller is drawn again each frame.
- The palette calls exist on an indexed canvas only: on an RGBA canvas they do not compile. An entry outside 0–255, or a range whose `first` is past its `last`, fails.

The demoscene gallery in `demos/demoscene/` draws its effects on indexed canvases of 320 × 200: `gallery/canvas_effect.hh` is their base, and `effects/fire/`, `effects/copper/` and `effects/palette_fades/` build fires, copper bars and fades on the calls above.

---

## Next

- [Colour and blending](./colour-and-blending.md): colours, blend modes and alpha.
- [Simplex](../simplex.md): the one-class application whose screen is a canvas.
