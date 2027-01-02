---
title: Text
description: Text in neutrino — fonts (the built-in BIOS and DOS fonts, TrueType, bitmap and vector font files, your own glyphs), drawing text at a point, at a world position or wrapped in a box with draw_text, text_params, sharp scaled text, measuring, wrapping, fitting and hit-testing text, and text written into CPU images or bit masks.
---

# Text

Text is drawn through the painter like everything else: each glyph is a picture of the font's atlas, drawn as `draw_picture` draws one. So text follows the scene's painter state — its target, blend and clip — lands on layers, fades with them, and turns with them.

```cpp
#include <neutrino/video/text.hh>

class title_scene final : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}

        void render() override {
            neutrino::draw_text(neutrino::point{320, 60}, "KRYPTON EGG", m_font,
                                {.color = neutrino::colors::gold, .align = neutrino::text_align::center, .scale = 3.0f});
        }
    private:
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

---

## Fonts

A `neutrino::font` is a registered font: its glyphs uploaded as an atlas, with its metrics. It is an owner like `atlas` and `texture`: move-only, unregistered when it goes. Keep it as a scene member, made in the member initialiser or in `on_enter()` — never as a global, as it needs a running application. Every text call takes the font as it is; it converts to the `font_id` the calls take.

| Made with | Gives |
|---|---|
| `font::create(bios_font::vga_8x16)` | a built-in IBM PC font: `cga_8x8`, `ega_8x14` or `vga_8x16`, code page 437, nearest-filtered. No file needed |
| `font::create(xlib_font::var6x8)`, and `chen_font`, `cygraph_font`, `grafx_font`, `spx_font`, `pix2_font` | one of 136 built-in fonts of DOS libraries and programs ([below](#the-built-in-dos-fonts)), nearest-filtered. No file needed |
| `font::create(bytes, face, {.pixel_size = 24})` | a TrueType or OpenType font, rasterised at 24 pixels per em, antialiased, linear-filtered |
| `font::create(bytes)` | a bitmap font file (a Windows `.fon` and others the decoders know), at its own size |
| `font::create(bytes, 0, {.pixel_size = 30})` | a vector font file (a BGI `.chr`): scalable, so it needs a size, as TrueType does |
| `font.at_size(32)` | a scalable font's face at another size, sharing the face |
| `font::create(std::move(glyphs))`, `font::create(std::move(glyphs), mapping)` | your own glyphs, built with a `glyph_atlas_builder`: a font cut from a sprite sheet, a gradient font baked in code. Without a mapping, each glyph's id is its code point |

`font_options` (the third argument of `create` for files) chooses the `pixel_size`, the `glyphs` rasterised for TrueType (`basic_latin` or `latin1`, plus `extra_glyphs`), `monochrome` hinting for crisp 1-bit text, a synthetic `bold` or `italic` style, and the `filter`.

**What throws.** `create` from a file throws when no decoder recognises the data (for TrueType data, the message says when onyx_font is built without TrueType), the decoder fails, a scalable font has no positive `pixel_size`, or a bitmap font is given a size other than its own. `create` of a built-in font throws for a value that names none. `at_size` throws on a font that was not made from a scalable font file, or was moved from, and for a size that is not positive. Every `create` and `at_size` throws when the application is not ready.

- **Bitmap fonts scale by whole numbers.** Draw them with `text_params::scale` of 2 or 3, and keep them nearest-filtered: every font pixel becomes a crisp block.
- **Antialiased scalable fonts stay sharp at any scale.** Text of a TrueType font not made `monochrome`, or of a vector font, that `text_params::scale` or the target's logical presentation makes larger or smaller is drawn again from the font's face at the scaled size: the font's size × the scale × the target's pixels per render unit, rounded to a whole pixel. So a 640 × 360 game in a 1920 × 1080 window draws its TrueType text at three times its size on the window's pixels, not magnified. The layout and the layout box stay the font's own, scaled. A size is made the first time it is drawn and dropped after 120 frames without being drawn. Past 512 pixels, the glyphs of 512 pixels, or the font's own when they are larger, are magnified the rest. Monochrome glyphs keep their pixels, scaled, as bitmap ones do.
- **`at_size` makes another size** with a layout of its own: the face's metrics at that size, where scaled text keeps its font's metrics times the scale.
- **A font about to go gives no id.** `font_id id = font::create(...)` does not compile: the font would be gone at the end of the line.
- **Queries:** `get_font_properties(font)` (line height, baseline, space advance), `get_glyph_properties(font, code_point)`, and `has_glyph(font, code_point)` to choose between fonts.

### The built-in DOS fonts

Besides the three BIOS fonts, 136 fonts of DOS libraries and programs are built in, each collection an enum that `font::create` takes. All are in code page 437 and nearest-filtered unless told otherwise (`font::create(which, format, filter)`); all but GrafX's `littn2` are bitmap fonts, and scale as bitmap fonts do. Each collection is credited as its authors wrote:

| Enum | Fonts | From | Credit |
|---|---|---|---|
| `xlib_font` | 9 small hand-tuned faces, most of them proportional, 4 to 11 rows: `tiny4`, `smalthin`, `fixed6x8`, `var6x8`, `crisp6x9`, `varswisl`, `varswisb`, `modernb`, `timpani` | XLIB, Themie Gouthas' Mode X library for DOS (1992–1993) | placed in the public domain by XLIB's manual, which asks that it be passed on unmodified |
| `chen_font` | 34, named by style and size, from `small_6x6` to `round_24x24`; `thin_8x8`, `simple_8x8`, `simple_12x12`, `roman_12x16`, `bold_16x16`, `gothic_16x16`, `roman_16x16` and `simple_16x16` are proportional | Jou-Nan Chen's VGA and SuperVGA programs for DOS (1994) | "Copyright (C) 1994 by Jou-Nan Chen" |
| `cygraph_font` | 61, named after the unit's constants, 6 to 16 rows, 8 pixels wide but for `font8x8thin` and `small_font`, which draw 7 columns and move by 6 | Cyest Graph 3.2, the VESA graphics unit of Prana's PC's Cyest Desk (1997) | "Copyright (c) 1997 Prana's PC. All right reserved." |
| `grafx_font` | 24, named after their files; 22 of them 8 × 16, moving by 9 | GrafX 1.4, Stefan Goehler's VESA graphics unit for Turbo Pascal (1996–1998) | "(c) 1996-1998 by Stefan Goehler, Germany" |
| `spx_font` | 7, 4 to 8 rows: `stop`, `defsfn`, `mono8`, `scifi`, `west`, `sysf`, `tiny` | the font demo of the SPX Library 3.0, Scott D. Ramsay's VGA game library for Turbo Pascal (1993) | "The SPX Library Copyright 1993 Scott D. Ramsay" |
| `pix2_font` | 1, `small_font`: most letters 3 × 5 | Pix2 1.4.1, a VGA game library for Turbo Pascal (1997) | "Copyright(c)1997, Jonathan Nicolas, Ethan Brodsky, Jason Morriss, Yuri Kirsanov" |

- **Many have only part of code page 437**, often the codes 32 to 127, and a few draw some codes blank. `has_glyph` tells which codes a font has; the header, `<neutrino/video/text/font.hh>`, notes the codes of XLIB's, Chen's and SPX's fonts.
- **Some draw other letters on Latin codes.** Cyest Graph's `cyrillic`, `greek`, `hebrew` and `thai` draw their letters on the Latin letters' codes. Chen's `chinese_16x16` has 45 Chinese characters on the codes 97 to 141, Chen's name 陳洲男 among them, and a space; his `lcd_16x16` and three 24 × 24 fonts have only the digits, the capitals and a space.
- **GrafX's `hyena` is antialiased**: its pixels are grey levels, drawn as coverage.
- **GrafX's `littn2` is scalable**: a vector font, made at its native size, 28 pixels, where a capital is 18 tall. `at_size` makes it at others, and it stays sharp scaled, as other antialiased scalable fonts do.
- **SPX's fonts are drawn as masks**: `scifi`'s shades are not kept.

`bios_font_rows(bios_font)` gives a BIOS font's ROM table as the BIOS handed it to a program (int 10h, function 1130h): 256 glyphs in code page 437 order, of 8, 14 or 16 rows, a byte a row with the leftmost pixel in bit 7. It needs no application: for code that reads glyphs as DOS programs did, a scroller that walks a letter's pixels, say. The glyphs are the ones `font::create` draws; a value that names no BIOS font throws.

```cpp
// Row y of glyph c is byte c * rows + y.
const std::span <const std::uint8_t> vga = neutrino::bios_font_rows(neutrino::bios_font::vga_8x16);
const bool lit = ((vga[static_cast <unsigned char>('A') * 16 + y] >> (7 - x)) & 1) != 0;   // pixel (x, y) of 'A'
```

---

## Drawing text

```cpp
neutrino::rect draw_text(const point& position, std::string_view text, font_id font, const text_params& params = {});
neutrino::rect draw_text(world_pos position, std::string_view text, font_id font, const text_params& params = {});
neutrino::rect draw_text(const rect& box, std::string_view text, font_id font, const text_params& params = {});
```

**At a point**, the point holds the text: `y` is the top of the first line; `x` is the text's left edge for `text_align::left`, its centre for `center`, its right edge for `right`. Several lines are aligned within the widest one, so centred lines are centred on `x`.

**At a world position**, the text is held as at a point, at the render pixel the [camera](./camera.md) puts the position on, and at the font's own size whatever the zoom, so a label on a world object stays readable. A scene that has set no camera throws.

**In a box**, the text is wrapped to the box's width and each line aligned within it. Lines past the box's bottom are drawn too: [clip](./painter.md#the-clip) the box to cut them off.

All three return the **layout box**, in render pixels: where the lines went, from the leftmost line's start to the rightmost line's end, from the top to the last line's bottom. It does not depend on the letters' shapes, and trailing spaces are not in it — right for a background behind the text or a cursor after it.

`text_params` says how:

| Field | Default | Does |
|---|---|---|
| `color` | white | the glyphs' tint: multiplies their colour and alpha, so white glyphs take it |
| `align` | `left` | `left`, `center` or `right`, within the wrap width or the widest line |
| `scale` | 1 | multiplies every metric; keep it whole for bitmap fonts. Antialiased scalable fonts are drawn at the scaled size ([above](#fonts)) |
| `letter_spacing` | 0 | extra pixels between characters |
| `line_spacing` | 0 | extra pixels between lines |
| `tab_width` | 4 | tab stops every so many space advances |

- **Text is UTF-8.** `'\n'` ends a line (`"\r\n"` too), `'\t'` moves to the next tab stop. A character the font has no glyph for draws the font's default glyph — `?` for TrueType — or nothing.
- **Positions are whole pixels**, so text never blurs between them.
- **The draw call follows the painter**: render units, the pixel snap, the scene's blend and clip, and failures counted.
- **What throws:** an unknown font, a scale that is not positive, or no current scene; for an antialiased scalable font, also a scale that is not finite, or a size its face cannot be drawn at; at a `world_pos`, a scene without a camera. Text needs a GPU target: inside `WITH_TARGET(canvas)` it throws (a [canvas](./canvas.md) has a `draw_text` of its own, in the CGA's 8 × 8 font).

### A shadow and an outline

A shadow is the text drawn first in black, a pixel or two down and right; an outline is the text drawn eight times round its place, then once on top:

```cpp
void draw_outlined(neutrino::point p, std::string_view s, const neutrino::font& f) {
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx != 0 || dy != 0) {
                neutrino::draw_text(neutrino::point{p.x + dx, p.y + dy}, s, f, {.color = neutrino::colors::black});
            }
        }
    }
    neutrino::draw_text(p, s, f, {.color = neutrino::colors::white});
}
```

Translucent text drawn this way blends its copies over each other. For a translucent outlined label, draw it opaque into a layer and fade the layer.

---

## Measuring and laying out

The layout calls (`<neutrino/video/text/text_layout.hh>`) work out where text goes without drawing it. They need no scene: use them in `fixed_update()` or a constructor.

| Call | Gives |
|---|---|
| `measure(text, font, params, wrap_width)` | the size of the laid-out text: the widest line and the height of all lines |
| `wrap(text, font, width, params)` | the lines, as byte ranges, no wider than `width`; breaks at spaces, and inside a word wider than the width |
| `fit(text, font, width, params)` | how many bytes of the first line fit in `width`, and their width: for truncating with "…" |
| `offset_of(text, font, index, params, wrap_width)` | where the caret before byte `index` goes |
| `index_at(text, font, position, params, wrap_width)` | the byte index nearest a position: what a click in a text field picks |

```cpp
// A panel just big enough for its text, centred on the screen.
const neutrino::dim size = neutrino::measure(message, m_font, {.scale = 2.0f}, 300);
const neutrino::rect panel{320 - size.width / 2 - 8, 180 - size.height / 2 - 8, size.width + 16, size.height + 16};
neutrino::draw_rect_fill(panel, neutrino::color{0, 0, 0, 200});
neutrino::draw_text(neutrino::rect{panel.x + 8, panel.y + 8, size.width, size.height}, message, m_font,
                    {.align = neutrino::text_align::center, .scale = 2.0f});
```

A typewriter reveals text a letter at a time by drawing a growing prefix of it. Wrap the whole text first and draw the prefix line by line, so a word does not jump to the next line as it is typed.

---

## Text off the painter

Two calls write text without a scene, from the font's glyphs kept in system memory:

- **`render_text(image, position, text, font, params)`** draws text into a CPU `image`, blended as `draw_text` would draw it: a texture made once with text baked in, a save file's label, a generated picture.
- **`text_mask(text, font, params)`** returns a `bitmask` of the pixels the text covers, one bit each: for code that writes text into buffers of its own — palette indices, a scroller's columns, a fire effect that burns letters.

Scaled text of an antialiased scalable font comes from its face drawn at the scaled size here too, as `draw_text` draws it. Both throw for an unknown font, a scale that is not positive, or a blit that fails, and for an antialiased scalable font, for a scale that is not finite or a size its face cannot be drawn at; `render_text` also for an empty image.

---

## Next

- [Colour and blending](./colour-and-blending.md): the colours text and everything else is drawn in.
- [HUD and text](../../howto/hud-and-text.md): scores, floating numbers, blinking and counting text.
