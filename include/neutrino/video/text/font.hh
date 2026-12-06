//
// Created by igor on 08/11/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include <onyx_font/decoder.hh>

#include <neutrino/video/text/glyph_atlas.hh>
#include <neutrino/video/text/glyph_mapping.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/detail/generic_handle.hh>

#include <neutrino/video/atlas/texture_atlas.hh>

namespace neutrino {
    namespace detail {
        struct font_id_tag;
    }

    /**
     * @brief Opaque handle to a registered font and its glyph atlas.
     */
    using font_id = detail::generic_handle <detail::font_id_tag>;

    /**
     * @brief Register a font built with a glyph_atlas_builder.
     *
     * Uploads the glyph pictures as a texture atlas and keeps the font and glyph properties.
     * Each glyph's id is taken as its Unicode code point; code points without a glyph draw
     * the glyph whose id is @c font_properties::default_glyph, when the font has it.
     *
     * @throws std::runtime_error when the application is not ready.
     */
    [[nodiscard]] NEUTRINO_EXPORT font_id register_font(glyph_atlas&& glyphs,
        atlas_texture_format format = atlas_texture_format::automatic,
        texture_filter filter = texture_filter::linear);

    /**
     * @brief Register a font whose glyph ids are not code points (font_plan.md F3, FM2).
     *
     * @p mapping takes code points to the atlas's glyph ids; many code points may share a
     * glyph. Unmapped code points draw the glyph whose id is @c font_properties::default_glyph,
     * when the font has it. Glyphs the mapping does not reach are kept (the default glyph may
     * be one of them).
     *
     * @throws std::runtime_error when @p mapping names a glyph id the atlas does not have, or
     *         the application is not ready.
     */
    [[nodiscard]] NEUTRINO_EXPORT font_id register_font(glyph_atlas&& glyphs,
        const glyph_mapping& mapping,
        atlas_texture_format format = atlas_texture_format::automatic,
        texture_filter filter = texture_filter::linear);

    // ------------------------------------------------------------------------------------
    // Font files: decoders (the same arrangement as image decoders)
    // ------------------------------------------------------------------------------------

    /// A bitmap font format: recognises its data (@c sniff) and loads a face from it.
    using bitmap_font_decoder = onyx_font::bitmap_font_decoder;
    /// A stroke (vector) font format, like Borland BGI.
    using vector_font_decoder = onyx_font::vector_font_decoder;
    /// An outline font format, like TrueType / OpenType.
    using outline_font_decoder = onyx_font::outline_font_decoder;

    /**
     * @brief Add a bitmap font decoder, tried after the built-in ones (GEM, Windows FNT / FON).
     * @throws std::runtime_error when @p dec is null.
     */
    NEUTRINO_EXPORT void register_font_decoder(std::unique_ptr <bitmap_font_decoder> dec);

    /**
     * @brief Add a vector font decoder, tried after the built-in ones (BGI, Windows vector FON).
     * @throws std::runtime_error when @p dec is null.
     */
    NEUTRINO_EXPORT void register_font_decoder(std::unique_ptr <vector_font_decoder> dec);

    /**
     * @brief Add an outline font decoder, tried after the built-in one (TrueType / OpenType /
     *        TrueType collections, when onyx_font is built with TrueType support).
     * @throws std::runtime_error when @p dec is null.
     */
    NEUTRINO_EXPORT void register_font_decoder(std::unique_ptr <outline_font_decoder> dec);

    /// The code points a TrueType / OpenType font is rasterised for (font_plan.md P8).
    enum class glyph_set {
        basic_latin, ///< U+0020 to U+007E
        latin1       ///< U+0020 to U+007E and U+00A0 to U+00FF
    };

    /// Synthetic styles, drawn by onyx_font for scalable fonts.
    struct font_style {
        /// Stems grow by 1/24 of the size, at least a pixel; advances do not change.
        bool bold = false;
        /// Glyphs lean right, sheared around the baseline.
        bool italic = false;
    };

    /**
     * @brief How a font file is registered.
     *
     * Bitmap fonts are drawn at their own size (scale them with @c text_params::scale);
     * scalable ones (TrueType / OpenType, BGI and other vector fonts) at @ref pixel_size,
     * and at other sizes through font_at_size().
     */
    struct font_options {
        /// TrueType / OpenType: pixels per em; vector fonts: pixels from the lowest descender
        /// to the highest ascender. Required for scalable fonts; a bitmap font takes 0 or
        /// its own pixel height.
        float pixel_size = 0;
        /// TrueType / OpenType: the code points rasterised, with @ref extra_glyphs. Code points the
        /// face has no glyph for are left out. Vector fonts rasterise all their glyphs.
        glyph_set glyphs = glyph_set::latin1;
        /// TrueType / OpenType: more code points to rasterise. Read during registration only.
        std::u32string_view extra_glyphs{};
        /// TrueType / OpenType: hinted for 1-bit pixels, without antialiasing.
        bool monochrome = false;
        /// Scalable fonts; bitmap fonts draw unstyled.
        font_style style{};
        /// nullopt: nearest for 1-bit glyphs (bitmap fonts, monochrome TrueType), linear for
        /// antialiased ones (TrueType, vector fonts).
        std::optional <texture_filter> filter{};
        atlas_texture_format format = atlas_texture_format::automatic;
    };

    /**
     * @brief Register face @p face of a font file, decoded by the first registered decoder that
     *        recognises @p data: bitmap decoders first, then vector, then outline ones.
     *
     * Glyphs are white with coverage as alpha. Bitmap and vector fonts reach their glyphs
     * through the font's character set (CP437, Windows-1252, Latin-1); TrueType / OpenType
     * fonts through Unicode. Code points without a glyph draw the font's default glyph (for
     * TrueType / OpenType, '?').
     *
     * A scalable font keeps its face: font_at_size() draws it at other sizes, and the face is
     * freed with the last of them.
     *
     * @throws std::runtime_error when no decoder recognises the data (TrueType data with
     *         onyx_font built without TrueType support says so), the decoder fails, a scalable
     *         font has no positive @c pixel_size, a bitmap font is given another size than its
     *         own, or the application is not ready.
     */
    [[nodiscard]] NEUTRINO_EXPORT font_id register_font(std::span <const std::uint8_t> data,
        std::size_t face = 0,
        const font_options& options = {});

    /// @brief Register face @p face of a bitmap font file, decoded by @p dec.
    /// @throws std::runtime_error when the decoder fails, @c options.pixel_size is neither 0
    ///         nor the font's own, or the application is not ready.
    [[nodiscard]] NEUTRINO_EXPORT font_id register_font(std::span <const std::uint8_t> data,
        const bitmap_font_decoder& dec,
        std::size_t face = 0,
        const font_options& options = {});

    /**
     * @brief The face of @p font at another size: a new font with the same options, sharing
     *        the face. Unregister it like any font.
     *
     * @throws std::runtime_error when @p font is unknown or was not registered from a scalable
     *         font file (bitmap fonts scale with @c text_params::scale), @p pixel_size is not
     *         positive, or the application is not ready.
     */
    [[nodiscard]] NEUTRINO_EXPORT font_id font_at_size(font_id font, float pixel_size);

    /// The IBM PC BIOS fonts (Code Page 437, 256 glyphs, 8 pixels wide).
    enum class bios_font {
        cga_8x8,
        ega_8x14,
        vga_8x16
    };

    /// @brief Register a built-in BIOS font.
    /// @throws std::runtime_error when the application is not ready.
    [[nodiscard]] NEUTRINO_EXPORT font_id register_font(bios_font which,
        atlas_texture_format format = atlas_texture_format::automatic,
        texture_filter filter = texture_filter::linear);

    // ------------------------------------------------------------------------------------
    // Queries
    // ------------------------------------------------------------------------------------

    /// @brief The font's properties (line height, baseline, space advance, ...).
    /// @throws std::runtime_error for an unknown font.
    [[nodiscard]] NEUTRINO_EXPORT font_properties get_font_properties(font_id font);

    /**
     * @brief The glyph drawn for @p code_point: its own, else the font's default glyph.
     *
     * @return nullopt when the font has neither (the code point draws nothing).
     * @throws std::runtime_error for an unknown font.
     */
    [[nodiscard]] NEUTRINO_EXPORT std::optional <glyph_properties> get_glyph_properties(font_id font,
        char32_t code_point);

    /**
     * @brief Whether the font has a glyph of its own for @p code_point; the default glyph does
     *        not count. For choosing between fonts.
     * @throws std::runtime_error for an unknown font.
     */
    [[nodiscard]] NEUTRINO_EXPORT bool has_glyph(font_id font, char32_t code_point);

    /**
     * @brief Unregister a font and its texture atlas.
     *
     * Does nothing for an invalid id, an id already unregistered, or after the application
     * is torn down.
     */
    NEUTRINO_EXPORT void unregister_font(font_id font);
}
