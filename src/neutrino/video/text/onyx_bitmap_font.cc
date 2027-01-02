//
// Created by igor on 08/11/2026.
//

#include "video/text/onyx_bitmap_font.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>
#include <onyx_font/charset.hh>

namespace neutrino {
    namespace {
        std::int16_t to_int16(int v, const char* what) {
            ENFORCE(v >= std::numeric_limits <std::int16_t>::min() && v <= std::numeric_limits <std::int16_t>::max(),
                    "Bitmap font", what, "is out of range:", v);
            return static_cast <std::int16_t>(v);
        }

        int advance_of(const onyx_font::bitmap_font& font, std::size_t glyph) {
            const auto& s = font.get_spacing_at(glyph);
            return s.a_space.value_or(0) + s.b_space.value_or(font.get_glyph_at(glyph).width()) + s.c_space.value_or(0);
        }

        // The 8-bit charsets have ASCII below 0x80 and every other character in the BMP, so the
        // BMP holds every code point that encodes to a byte.
        constexpr char32_t last_code_point = 0xFFFF;
    }

    std::span <const std::uint8_t> hyena_coverage() noexcept {
        static const auto table = [] {
            std::array <std::uint8_t, 256> out{};
            for (int i = 0; i < 32; i++) {
                const int grey = 2 * i; // of the DAC's 63
                out[static_cast <std::size_t>(32 + i)] = static_cast <std::uint8_t>((grey * 255 + 31) / 63);
            }
            return out;
        }();
        return table;
    }

    converted_font convert_bitmap_font(const onyx_font::bitmap_font& font,
                                       std::span <const std::uint8_t> coverage) {
        ENFORCE(coverage.empty() || coverage.size() == 256, "Bitmap font", font.get_name(), ": a coverage of",
                coverage.size(), "values, not 256");
        // Every code with its glyph, ascending. A glyph's id is the first code that shows it: the
        // font's codes, where no two codes share a glyph.
        const auto codes = font.get_codes();
        ENFORCE(!codes.empty(), "Bitmap font", font.get_name(), "has no codes");
        std::vector <std::optional <std::uint32_t>> id_of(font.glyph_count());
        for (const auto& [code, glyph] : codes) {
            if (!id_of[glyph]) {
                id_of[glyph] = static_cast <std::uint32_t>(code);
            }
        }

        const auto& m = font.get_metrics();
        font_properties props;
        props.line_height = to_int16(m.pixel_height + m.external_leading, "line height");
        props.baseline = to_int16(m.ascent, "ascent");
        const auto break_glyph = font.find_glyph(font.get_break_char());
        props.space_advance = to_int16(break_glyph ? advance_of(font, *break_glyph) : m.avg_width, "space advance");
        const auto default_glyph = font.find_glyph(font.get_default_char());
        props.default_glyph = default_glyph ? *id_of[*default_glyph] : static_cast <std::uint32_t>(font.get_default_char());

        glyph_atlas_builder <glyph_atlas_format::alpha> builder(props);
        const int ascent = m.ascent;
        for (std::size_t g = 0; g < font.glyph_count(); g++) {
            if (!id_of[g]) {
                continue; // no code shows it
            }
            const auto glyph = font.get_glyph_at(g);
            const int a = font.get_spacing_at(g).a_space.value_or(0);
            builder.start_glyph(*id_of[g], {.advance = static_cast <float>(advance_of(font, g))});
            // Bitmap rows start at the cell top; the baseline is `ascent` below it.
            if (coverage.empty()) {
                bitmask mask(glyph.width(), glyph.height());
                for (std::uint16_t y = 0; y < glyph.height(); y++) {
                    for (std::uint16_t x = 0; x < glyph.width(); x++) {
                        mask.set(x, y, glyph.pixel(x, y)); // ink: any value but the transparent one
                    }
                }
                builder.put_mask(a, -ascent, mask, 0xFF);
            } else {
                for (std::uint16_t y = 0; y < glyph.height(); y++) {
                    for (std::uint16_t x = 0; x < glyph.width(); x++) {
                        if (glyph.pixel(x, y)) {
                            builder.put(a + x, y - ascent, coverage[glyph.value(x, y)]);
                        }
                    }
                }
            }
            builder.end_glyph();
        }

        // Ascending code points: each bind appends or extends the last range.
        glyph_mapping mapping;
        const auto set = font.get_charset();
        if (set == onyx_font::charset::unicode) {
            for (const auto& [code, glyph] : codes) {
                mapping.bind(code, *id_of[glyph]);
            }
        } else {
            for (char32_t cp = 0; cp <= last_code_point; cp++) {
                if (const auto code = onyx_font::encode_char(set, cp)) {
                    if (const auto glyph = font.find_glyph(*code)) {
                        mapping.bind(cp, *id_of[*glyph]);
                    }
                }
            }
        }

        return {std::move(builder).build(), std::move(mapping)};
    }
}
