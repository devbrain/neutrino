---
sidebar_position: 2
title: "An oldschool intro"
description: A 320 × 200 intro in 256 colours — a plasma that flows and copper bars that move without a pixel drawn again, a sine scroller, and a fade in and out, all through the palette.
---

# Part 2: An oldschool intro

A demo intro as the DOS and Amiga demos made them: a plasma that flows in the middle, copper
bars moving in a strip at the top and the bottom, a message waving across on a sine, and the
whole screen fading in from black and out again.

The trick of those demos is that the screen holds palette entries, not colours, and the palette
can change every frame. The program's own opening comment says how it uses that:

```cpp
// The screen holds palette entries, not colours, and the palette can change every frame.
// The DOS and Amiga demos built their effects on that, and so does this one:
//   - the plasma is drawn once; turning its entries round each frame makes it flow;
//   - each row of the top and bottom strips is an entry of its own, so recolouring those
//     entries moves the copper bars without drawing a pixel;
//   - only the scroller is drawn every frame: its band of the plasma is put back, then the
//     letters go on top.
// The screen fades in from black at the start, and out again on Escape.
```

| Effect | Drawn | Moved by |
|---|---|---|
| The plasma | Once, in `on_create()` | `cycle_palette()` every frame |
| The copper bars | Once, a line for each row | `set_palette_color()` on each row's entry every frame |
| The scroller | Every frame, over its band of the plasma put back | Its letters' positions |
| The fade | Never | `fade_palette()` |

The full source is `tutorials/simplex/02_intro/intro.cc`. The reference for everything here is
the [Simplex](../../concepts/simplex.md) concept page, and its section
[The screen](../../concepts/simplex.md#the-screen) in particular.

---

## Step 1: The screen and its palette plan

Besides Simplex, the program includes the builders of palettes and pictures:

```cpp
#include <neutrino/simplex/entry_point.hh>
#include <neutrino/simplex/application.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette_builder.hh>

using namespace neutrino;
```

The `using namespace` lets the program write the engine's names without `neutrino::`: `palette`,
`color`, `palette_builder`, `image`.

The screen is 320 × 200, the VGA's mode 13h, shown three times as big:

```cpp
constexpr int screen_w = 320;
constexpr int screen_h = 200;
```

```cpp
SIMPLEX_MAIN(intro, screen_w, screen_h, "Oldschool intro", 3.0f);
```

The 256 palette entries are shared out before anything is drawn. Each effect owns a range, so
changing one effect's entries never touches another's:

```cpp
// How the 256 palette entries are shared out.
constexpr int letters_first = 1; // 1-7: the scroller's letters
constexpr int white = 8; // 8: the strips' text
constexpr int copper_first = 16; // 16-63: one entry for each row of the two strips
constexpr int plasma_first = 64; // 64-255: the plasma, turned round every frame
constexpr int plasma_last = 255;
constexpr int plasma_colours = plasma_last - plasma_first + 1;
```

Entry 0 is left black: the letters' shadows and the text's are drawn in it.

The program's palette is made once, as a member, and given to the screen in the constructor:

```cpp
intro() {
    set_palette(m_palette);
}
```

```cpp
palette m_palette = make_palette();
```

`set_palette()` is a setting, like the screen's size: it is for before startup, so the
constructor is its place. A member's initialiser runs before the constructor's body, so
`m_palette` is ready when `set_palette()` takes it.

---

## Step 2: Making the palette

`make_palette()` fills a `palette_builder` of 256 entries, as a DOS demo loaded its own palette:
seven bright colours for the letters, white for the strips' text, and 192 entries of plasma:

```cpp
// The palette the program starts with, as a DOS demo loaded its own. The copper entries
// start black: on_update() gives them their colours.
palette make_palette() {
    palette_builder b(256);
    b.set(letters_first, std::array <color, 7>{
              {
                  {255, 90, 90, 255},
                  {255, 180, 70, 255},
                  {255, 245, 90, 255},
                  {110, 255, 120, 255},
                  {100, 235, 255, 255},
                  {140, 160, 255, 255},
                  {245, 130, 255, 255}
              }
          });
    b.set(white, colors::white);
```

The plasma's colours are three sine waves, one for each channel, a third of a turn apart. Over
the 192 entries each wave goes once round, so the last colour leads back into the first. That
matters: the plasma will be turned round these entries for ever, and a gradient that did not
end where it starts would show a seam.

```cpp
// The plasma: dark, cool colours that end where they start, so turning them round
// shows no seam, and the bright letters stand out on them.
for (int i = 0; i < plasma_colours; ++i) {
    const float a = tau * static_cast <float>(i) / static_cast <float>(plasma_colours);
    const auto channel = [a](float phase, float low, float high) {
        const float wave = 0.5f + 0.5f * std::sin(a + phase);
        return static_cast <std::uint8_t>(std::lround(low + (high - low) * wave));
    };
    b.set(plasma_first + i, color{
              channel(0.0f, 20.0f, 150.0f), channel(tau / 3.0f, 10.0f, 100.0f),
              channel(2.0f * tau / 3.0f, 60.0f, 190.0f), 255
          });
}
return std::move(b).build();
```

A `palette_builder` starts with every entry opaque black, so the entries left unset, 0 and the
copper entries among them, are black.

---

## Step 3: The plasma, drawn once

Each pixel of the plasma is a palette entry: four sine waves of its position added up, the sum
running through the plasma's entries twice.

```cpp
// The plasma's entry at (x, y): four sine waves added, their sum running through the
// gradient twice.
std::uint8_t plasma_entry(int x, int y) {
    const auto fx = static_cast <float>(x);
    const auto fy = static_cast <float>(y);
    const float v = std::sin(fx / 16.0f) + std::sin(fy / 8.0f) + std::sin((fx + fy) / 16.0f)
                    + std::sin(std::hypot(fx - 160.0f, fy - 100.0f) / 8.0f);
    const auto i = static_cast <int>((v + 4.0f) / 4.0f * static_cast <float>(plasma_colours));
    return static_cast <std::uint8_t>(plasma_first + i % plasma_colours);
}
```

The pixels are put into a picture, an `image`, made with an `indexed_image_builder` and the
screen's own palette:

```cpp
// Rows @p top to @p bottom (exclusive) of the plasma, as a picture made with the screen's
// palette: drawn, it keeps its palette entries, so it flows with the palette as the screen
// does.
image plasma_picture(const palette& pal, int top, int bottom) {
    indexed_image_builder b({screen_w, bottom - top}, pal);
    for (int y = top; y < bottom; ++y) {
        auto row = b.row(y - top);
        for (int x = 0; x < screen_w; ++x) {
            row[static_cast <std::size_t>(x)] = plasma_entry(x, y);
        }
    }
    return std::move(b).build();
}
```

The screen's palette is what makes the picture draw right. `draw_image()` on a 256-colour screen
keeps the entries of an indexed picture whose palette begins the screen's; any other picture's
pixels would become the nearest entries of their colours. The plasma needs its own entries, 64
to 255, on the screen, because turning those entries is what will make it flow.

`on_create()` draws the plasma between the two strips, once, and keeps the band the scroller
will run over:

```cpp
// The plasma, once; and its band under the scroller, to put back every frame.
draw_image(0, strip_h, plasma_picture(m_palette, strip_h, screen_h - strip_h));
m_band = plasma_picture(m_palette, band_top, band_bottom);
```

---

## Step 4: The copper strips

The strips at the top and the bottom are 24 rows each. Every row is a line in an entry of its
own, so the 48 rows take entries 16 to 63:

```cpp
// The strips: each row in an entry of its own, which on_update() recolours.
for (int row = 0; row < strip_h; ++row) {
    draw_line(0, row, screen_w - 1, row, copper_first + row);
    draw_line(0, screen_h - strip_h + row, screen_w - 1, screen_h - strip_h + row,
              copper_first + strip_h + row);
}
```

The lines are drawn in numbers, so the numbers are what the pixels hold. The entries are still
black: the bars get their colours in `on_update()`.

On the strips goes text in `white`, an entry the bars never change, with a shadow in entry 0
one pixel down and to the right:

```cpp
// Text on the strips, in an entry the bars never change.
draw_centred("NEUTRINO * SIMPLEX", (strip_h - 8) / 2);
draw_centred("PRESS ESC TO LEAVE", screen_h - strip_h + (strip_h - 8) / 2);
return true;
```

```cpp
void draw_centred(std::string_view text, int y) {
    const int x = (screen_w - static_cast <int>(text.size()) * 8) / 2;
    draw_text(x + 1, y + 1, text, 0);
    draw_text(x, y, text, white);
}
```

`draw_text()` writes in the built-in 8 × 8 font, so a line of text is 8 pixels for each letter
and 8 pixels high: that is how it is centred.

---

## Step 5: Fading in and out

`on_create()` starts by showing the whole palette as black:

```cpp
// Black until the first frames fade the palette in.
fade_palette(colors::black, 255);
```

`fade_palette(to, amount)` shows the palette mixed with `to`: 0 shows it as set, 255 shows every
entry as `to`. Only what is shown changes. The palette as set stays, and the other palette calls
still work on it, so the plasma flows and the bars move under the fade.

Each frame, `fade()` works out how much shows: everything after the first second, and less and
less in the second after Escape. When that second is over it returns `false`:

```cpp
// In from black over the first second; out after Escape, and then the end.
bool fade(float dt) {
    float shown = std::min(m_time / fade_seconds, 1.0f);
    if (m_leaving >= 0.0f) {
        m_leaving += dt;
        if (m_leaving >= fade_seconds) {
            return false;
        }
        shown = std::min(shown, 1.0f - m_leaving / fade_seconds);
    }
    fade_palette(colors::black, static_cast <std::uint8_t>(std::lround((1.0f - shown) * 255.0f)));
    return true;
}
```

---

## Step 6: `on_update()`

Escape starts the fade out; the end of the fade ends the program, because `on_update()` then
returns `false`:

```cpp
m_time += dt;
if (input.key(key::escape).pressed && m_leaving < 0.0f) {
    m_leaving = 0.0f;
}
if (!fade(dt)) {
    return false;
}
```

### The plasma flows

The plasma's colours move along its entries, 60 entries a second. A frame lasts a sixtieth of a
second or so, but not exactly, so the program adds up the fractions and turns the palette by the
whole steps they make, keeping the rest for the next frame:

```cpp
// The plasma flows: its colours move along its entries, the pixels stay.
m_cycle += dt * cycle_speed;
const int steps = static_cast <int>(m_cycle);
cycle_palette(plasma_first, plasma_last, steps);
m_cycle -= static_cast <float>(steps);
```

`cycle_palette(first, last, steps)` turns entries `first` to `last` round: one step moves each
colour to the next entry, and the last one's to the first. No pixel is drawn, yet the whole
plasma moves: the pixels hold entries, and the entries' colours changed.

### The copper bars move

Each row's entry gets its colour for this moment:

```cpp
// The copper bars move: each strip's rows get their colours for this moment.
for (int row = 0; row < strip_h; ++row) {
    set_palette_color(copper_first + row, copper_colour(row, m_time * 2.0f));
    set_palette_color(copper_first + strip_h + row, copper_colour(row, -m_time * 1.7f + 1.0f));
}
```

The colour of a row is the light of three bars, red, green and blue, each bobbing up and down
the strip on a sine a third of a turn from the others, brightest at its middle row and dark
three and a half rows away. Where bars cross, their light adds up:

```cpp
// The colour of row @p row of a copper strip at time @p t: three bars bobbing up and down,
// each lit brightest at its middle row, their light added where they cross.
color copper_colour(int row, float t) {
    static constexpr std::array <color, 3> bars{{{255, 60, 40, 255}, {60, 230, 80, 255}, {70, 110, 255, 255}}};
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    for (std::size_t k = 0; k < bars.size(); ++k) {
        const float middle = (strip_h - 1) / 2.0f
                             + std::sin(t + static_cast <float>(k) * tau / 3.0f) * (strip_h / 2.0f - 2.0f);
        const float light = std::max(0.0f, 1.0f - std::abs(static_cast <float>(row) - middle) / 3.5f);
        r += light * bars[k].r;
        g += light * bars[k].g;
        b += light * bars[k].b;
    }
    const auto channel = [](float v) { return static_cast <std::uint8_t>(std::min(255.0f, v)); };
    return {channel(r), channel(g), channel(b), 255};
}
```

The bottom strip runs its clock backwards and a little slower, so the two strips never move
alike. On the Amiga, the copper (its display coprocessor) made such bars by changing a colour
register from one scan line to the next; here each row has an entry of its own.

---

## Step 7: The scroller

The scroller is the only thing drawn every frame. Its letters ride a wave about row 100, at
most 28 rows up or down. The rows they can reach, their shadow included, are the band
`on_create()` kept:

```cpp
constexpr int strip_h = 24; // the copper strips at the top and the bottom
constexpr int letter = 16; // the 8x8 font at scale 2
constexpr int wave_middle = 100; // the line the scroller waves about
constexpr int wave_height = 28;
// The rows the scroller can reach, shadow included: put back from the plasma every frame.
constexpr int band_top = wave_middle - letter / 2 - wave_height;
constexpr int band_bottom = wave_middle + letter / 2 + wave_height + 2;
```

The screen keeps its pixels, so last frame's letters are still there. `draw_scroller()` first
puts the plasma back over the band, then draws the letters in their new places:

```cpp
void draw_scroller() {
    // The pixels persist, so last frame's letters are still there: put the plasma
    // back under them first.
    draw_image(0, band_top, m_band);
    // The message enters on the right, and starts again once it has left on the left.
    const float length = static_cast <float>(message.size()) * letter + screen_w;
    const float offset = std::fmod(m_time * scroll_speed, length);
    for (std::size_t i = 0; i < message.size(); ++i) {
        const auto x = static_cast <int>(static_cast <float>(screen_w) - offset)
                       + static_cast <int>(i) * letter;
        if (x <= -letter || x >= screen_w || message[i] == ' ') {
            continue;
        }
        // Each letter rides the wave where it is now.
        const float wave = std::sin(static_cast <float>(x) * 0.035f + m_time * 3.0f);
        const int y = wave_middle - letter / 2 + static_cast <int>(std::lround(wave * wave_height));
        const std::string_view one = message.substr(i, 1);
        draw_text(x + 2, y + 2, one, 0, 2); // the shadow, in black
        draw_text(x, y, one, letters_first + static_cast <int>(i % 7), 2);
    }
}
```

The band is drawn with the screen's palette, as the plasma was, so it keeps its entries and
flows with the rest of the plasma. Each letter is drawn on its own, at `draw_text()`'s scale 2:
each pixel of the 8 × 8 font becomes a square of 2 × 2, so a letter is 16 pixels wide. Its
height on the wave comes from where it is across the screen, so the message bends as it moves.
The letters take the seven letter entries in turn, and their shadows entry 0.

---

## Build and run

```bash
cmake --build build --target simplex_intro
./build/bin/simplex_intro
```

A 960 × 600 window opens and fades in from black: a plasma of dark, cool colours flowing in the
middle, coloured bars moving in the strips at the top and the bottom, and the message waving
across from the right. The window can be resized: the screen keeps its 320 × 200 pixels and is
shown scaled by a whole number.

| Key | Action |
|---|---|
| Escape | Fade out, then quit |

---

## Things to try

- **Turn the plasma the other way.** Make `cycle_speed` negative: `cycle_palette()` with a
  negative `steps` turns the entries the other way.
- **Leave the band.** Take out the `draw_image()` at the start of `draw_scroller()`: the
  letters smear across the plasma, because the screen keeps what was drawn.
- **Cycle the letters too.** Call `cycle_palette(letters_first, letters_first + 6)` every few
  frames: the colours run along the message, though each letter keeps its entry.
- **Other plasma colours.** Change the low and high values `channel()` is given in
  `make_palette()`. The plasma's pixels stay as they are; only what their entries show changes.
- **Other bars.** Give `copper_colour()` other bar colours, or more bars.
- **True colour.** Add `set_true_color()` to the constructor, and the program fails to start:
  `fade_palette()` fades a 256-colour screen only. Take the fades out, and the plasma stands
  still and the strips stay black: a true colour screen holds colours, so the palette calls
  change only what numbers draw from then on.

---

## Summary

- On a 256-colour screen the pixels hold palette entries; a palette change recolours the screen
  at the next frame, with no pixel drawn again.
- Give each effect its own range of entries, and make the palette once: `palette_builder`, then
  `set_palette()` in the constructor.
- `cycle_palette()` makes colours flow along a range; `set_palette_color()` recolours one entry;
  `fade_palette()` changes only what is shown.
- An indexed picture made with the screen's palette keeps its entries when `draw_image()` draws
  it.
- The screen keeps its pixels: put back what a moving thing covered before drawing it again.

Back to the **[Simplex track](./index.md)**, or on to the **[Simplex](../../concepts/simplex.md)**
concept page for every call the screen has.
