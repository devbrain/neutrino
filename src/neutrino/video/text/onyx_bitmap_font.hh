//
// Created by igor on 08/11/2026.
//

#pragma once

// onyx bitmap fonts (FNT, FON, GEM, BIOS, custom decoders) -> glyph_atlas + glyph_mapping.

#include <onyx_font/bitmap_font.hh>

#include <neutrino/video/text/glyph_atlas.hh>
#include <neutrino/video/text/glyph_mapping.hh>

namespace neutrino {
    struct converted_font {
        glyph_atlas glyphs;
        glyph_mapping mapping;
    };

    /**
     * @brief Draw an onyx bitmap font into an alpha glyph atlas.
     *
     * A glyph's id is the first of the font's codes that shows it; a glyph no code shows is left
     * out. The mapping takes every code point the font's charset encodes to a code of the font
     * (cp437's control-byte pictures included), or, for a Unicode font, each code to its glyph.
     * Font properties: baseline = ascent, line height = pixel height + external leading, space
     * advance = the break char's advance (the average width without one), default glyph = the
     * default char's glyph. Advance = A + B + C (B defaults to the bitmap width).
     */
    [[nodiscard]] converted_font convert_bitmap_font(const onyx_font::bitmap_font& font);
}
