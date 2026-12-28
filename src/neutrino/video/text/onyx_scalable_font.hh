//
// Created by igor on 06/12/2026.
//

#pragma once

// onyx scalable fonts (TrueType / OpenType, BGI and other vector fonts) -> glyph_atlas + glyph_mapping, at any size.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <onyx_font/text/font_source.hh>
#include <onyx_font/vector_font.hh>

#include <neutrino/video/text/font.hh>

#include "video/text/onyx_bitmap_font.hh"

namespace onyx_font {
    class ttf_font;
}

namespace neutrino {
    /// The font_options a scalable face keeps for every size drawn from it.
    struct scalable_options {
        glyph_set glyphs = glyph_set::latin1;
        std::u32string extra_glyphs;
        bool monochrome = false;
        font_style style{};
        texture_filter filter = texture_filter::linear;
        atlas_texture_format format = atlas_texture_format::automatic;
    };

    /**
     * @brief A scalable face, shared by every size registered from it: onyx's font, the data
     *        it reads, and the options its sizes are drawn with.
     *
     * Not copyable or movable: onyx's font_source points into the face's own members.
     */
    class scalable_face {
        public:
            /// @throws std::runtime_error when the decoder fails.
            [[nodiscard]] static std::shared_ptr <const scalable_face> load_vector(
                std::span <const std::uint8_t> data, const vector_font_decoder& dec, std::size_t face,
                const font_options& options);

#if defined(ONYX_FONT_HAS_LOADER_TTF)
            /// @throws std::runtime_error when the decoder fails.
            [[nodiscard]] static std::shared_ptr <const scalable_face> load_outline(
                std::span <const std::uint8_t> data, const outline_font_decoder& dec, std::size_t face,
                const font_options& options);
#endif

            scalable_face(const scalable_face&) = delete;
            scalable_face& operator=(const scalable_face&) = delete;
            ~scalable_face();

            [[nodiscard]] const onyx_font::font_source& source() const;
            [[nodiscard]] const scalable_options& options() const noexcept;
            /// The vector font, or null for an outline font.
            [[nodiscard]] const onyx_font::vector_font* vector() const noexcept;
            /// Whether its glyphs are drawn antialiased: a vector font's always, an outline
            /// font's unless it was asked for as monochrome.
            [[nodiscard]] bool antialiased() const noexcept;

        private:
            explicit scalable_face(const font_options& options);

            // An outline font reads these bytes for as long as it lives.
            std::vector <std::uint8_t> m_bytes;
            std::unique_ptr <onyx_font::vector_font> m_vector;
#if defined(ONYX_FONT_HAS_LOADER_TTF)
            std::unique_ptr <onyx_font::ttf_font> m_outline;
#endif
            // Borrows m_vector or m_outline; declared after them, so destroyed first.
            std::optional <onyx_font::font_source> m_source;
            scalable_options m_options;
    };

    /**
     * @brief Draw @p face at @p pixel_size into an alpha glyph atlas.
     *
     * Vector fonts: every glyph a code point reaches through the font's charset; glyph ids are
     * the font's byte codes. TrueType / OpenType: the glyph set and the extra glyphs the face
     * has, and its default character; glyph ids are code points. Each glyph is drawn around the
     * pen into a scratch area that grows while pixels touch its edge, so nothing is cut (synthetic
     * bold and italic reach past the metrics), and its picture is the box of the pixels drawn.
     * Font properties: baseline = round(ascent), line height = round(line height), space advance
     * = the space's advance, default glyph = the font's default character. Advances are the
     * unstyled ones, as onyx lays text out.
     *
     * @throws std::runtime_error when @p pixel_size is not positive, or the metrics do not fit.
     */
    [[nodiscard]] converted_font convert_scalable_font(const scalable_face& face, float pixel_size);
}
