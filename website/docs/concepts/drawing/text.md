---
title: Text
description: Text in neutrino — fonts (built-in BIOS fonts, TrueType, bitmap and vector font files, your own glyphs), drawing text at a point or wrapped in a box with draw_text, text_params, measuring, wrapping, fitting and hit-testing text, and text written into CPU images or bit masks.
---

# Text

Text is drawn through the painter like everything else: each glyph is a picture of the font's atlas, drawn as `draw_picture` draws one. So text follows the scene's painter state — its target, blend and clip — lands on layers, fades with them, and turns with them.

```cpp
#include <neutrino/video/text.hh>

class title_scene final : public neutrino::base_scene {
    public:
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
| `font::create(bytes, face, {.pixel_size = 24})` | a TrueType or OpenType font, rasterised at 24 pixels per em, antialiased, linear-filtered |
| `font::create(bytes)` | a bitmap font file (a Windows `.fon` and others the decoders know), at its own size |
| `font::create(bytes, 0, {.pixel_size = 30})` | a vector font file (a BGI `.chr`): scalable, so it needs a size, as TrueType does |
| `font.at_size(32)` | a scalable font's face at another size, sharing the face |
| `font::create(std::move(glyphs))`, `font::create(std::move(glyphs), mapping)` | your own glyphs, built with a `glyph_atlas_builder`: a font cut from a sprite sheet, a gradient font baked in code. Without a mapping, each glyph's id is its code point |

`font_options` (the third argument of `create` for files) chooses the `pixel_size`, the `glyphs` rasterised for TrueType (`basic_latin` or `latin1`, plus `extra_glyphs`), `monochrome` hinting for crisp 1-bit text, a synthetic `bold` or `italic` style, and the `filter`. A font file the decoders do not recognise, or a scalable font without a positive `pixel_size`, throws.

- **Bitmap fonts scale by whole numbers.** Draw them with `text_params::scale` of 2 or 3, and keep them nearest-filtered: every font pixel becomes a crisp block.
- **Scalable fonts scale by size.** Make another size with `at_size` rather than scaling the glyphs, which blurs them.
- **A font about to go gives no id.** `font_id id = font::create(...)` does not compile: the font would be gone at the end of the line.
- **Queries:** `get_font_properties(font)` (line height, baseline, space advance), `get_glyph_properties(font, code_point)`, and `has_glyph(font, code_point)` to choose between fonts.

---

## Drawing text

```cpp
neutrino::rect draw_text(const point& position, std::string_view text, font_id font, const text_params& params = {});
neutrino::rect draw_text(const rect& box, std::string_view text, font_id font, const text_params& params = {});
```

**At a point**, the point holds the text: `y` is the top of the first line; `x` is the text's left edge for `text_align::left`, its centre for `center`, its right edge for `right`. Several lines are aligned within the widest one, so centred lines are centred on `x`.

**In a box**, the text is wrapped to the box's width and each line aligned within it. Lines past the box's bottom are drawn too: [clip](./painter.md#the-clip) the box to cut them off.

Both return the **layout box**: where the lines went, from the leftmost line's start to the rightmost line's end, from the top to the last line's bottom. It does not depend on the letters' shapes, and trailing spaces are not in it — right for a background behind the text or a cursor after it.

`text_params` says how:

| Field | Default | Does |
|---|---|---|
| `color` | white | the glyphs' tint: multiplies their colour and alpha, so white glyphs take it |
| `align` | `left` | `left`, `center` or `right`, within the wrap width or the widest line |
| `scale` | 1 | multiplies every metric; keep it whole for bitmap fonts |
| `letter_spacing` | 0 | extra pixels between characters |
| `line_spacing` | 0 | extra pixels between lines |
| `tab_width` | 4 | tab stops every so many space advances |

- **Text is UTF-8.** `'\n'` ends a line (`"\r\n"` too), `'\t'` moves to the next tab stop. A character the font has no glyph for draws the font's default glyph — `?` for TrueType — or nothing.
- **Positions are whole pixels**, so text never blurs between them.
- **The draw call follows the painter**: render units, the pixel snap, the scene's blend and clip, and failures counted. An unknown font, a scale that is not positive, or no current scene throws.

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

---

## Next

- [Colour and blending](./colour-and-blending.md): the colours text and everything else is drawn in.
- [HUD and text](../../howto/hud-and-text.md): scores, floating numbers, blinking and counting text.
