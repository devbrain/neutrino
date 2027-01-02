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

#include <neutrino/video/atlas/atlas.hh>

namespace neutrino {
    namespace detail::handles {
        struct font_id_tag;
    }

    /**
     * @brief The id of a registered @ref font: what the drawing, layout and UI calls take. A
     *        font converts to it, and it is good while that font is.
     */
    using font_id = detail::handles::generic_handle <detail::handles::font_id_tag>;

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
     * @brief Add a bitmap font decoder, tried after the built-in ones (GEM, Windows FNT / FON,
     *        and the game font formats onyx_font reads).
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

    /// The code points a TrueType / OpenType font is rasterised for.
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
     * @brief How a font is made from a font file (font::create()).
     *
     * Bitmap fonts are drawn at their own size (scale them with @c text_params::scale);
     * scalable ones (TrueType / OpenType, BGI and other vector fonts) at @ref pixel_size,
     * and at other sizes through font::at_size().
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
        /// TrueType / OpenType: hinted for 1-bit pixels, without antialiasing. Scaled, a
        /// monochrome font's glyphs keep their pixels; an antialiased font's are drawn at the
        /// scaled size (draw_text.hh).
        bool monochrome = false;
        /// Scalable fonts; bitmap fonts draw unstyled.
        font_style style{};
        /// nullopt: nearest for 1-bit glyphs (bitmap fonts, monochrome TrueType), linear for
        /// antialiased ones (TrueType, vector fonts).
        std::optional <texture_filter> filter{};
        atlas_texture_format format = atlas_texture_format::automatic;
    };

    /// The IBM PC BIOS fonts (Code Page 437, 256 glyphs, 8 pixels wide).
    enum class bios_font {
        cga_8x8,
        ega_8x14,
        vga_8x16
    };

    /**
     * @brief The ROM table of BIOS font @p which, as the BIOS hands it to a program (int 10h,
     *        function 1130h).
     *
     * 256 glyphs in CP437 order of 8, 14 or 16 rows, a byte a row with the leftmost pixel in
     * bit 7: row y of glyph c is byte `c * rows + y`. The glyphs are the ones font::create()
     * draws. For code that reads glyphs as DOS programs did; it needs no application.
     *
     * @throws std::runtime_error for a value that names no BIOS font.
     */
    [[nodiscard]] NEUTRINO_EXPORT std::span <const std::uint8_t> bios_font_rows(bios_font which);

    /**
     * @brief The nine fonts of XLIB, Themie Gouthas' Mode X library for DOS (1992-1993): small
     *        hand-tuned faces, most of them proportional, in Code Page 437.
     *
     * FIXED6X8 has the codes 30 to 127, VAR6X8 30 to 126 and the others 32 to 127, 30 and 31
     * being CP437's arrows ▲ and ▼. Some codes draw blank: 127 (⌂) everywhere but in FIXED6X8,
     * which draws it, and VAR6X8, which has none; 126 (~) in MODERNB and TIMPANI; 95 (_) in
     * TINY4. XLIB's manual places the library in the public domain and asks that it be passed on
     * unmodified: its fonts come byte for byte, with that credit.
     */
    enum class xlib_font {
        tiny4,    ///< TINY4: proportional, 4 rows
        smalthin, ///< SMALTHIN: proportional, 6 rows
        fixed6x8, ///< FIXED6X8: 6 pixels wide, 8 rows; its ⌂ inks 7 columns, as XLIB drew it
        var6x8,   ///< VAR6X8: proportional, 8 rows
        crisp6x9, ///< CRISP6X9: proportional, 9 rows
        varswisl, ///< VARSWISL: proportional, light, 9 rows
        varswisb, ///< VARSWISB: proportional, bold, 9 rows
        modernb,  ///< MODERNB: proportional, bold, 10 rows
        timpani   ///< TIMPANI: proportional, 11 rows
    };

    /**
     * @brief A registered font: its glyph pictures, uploaded as a texture atlas, and its font and
     *        glyph properties. Move-only, as a @ref texture is: the font is unregistered when it
     *        goes, and one that goes after the application is torn down has nothing left to
     *        unregister.
     *
     * The drawing, layout and UI calls take the @ref font_id it converts to: a font is passed as
     * it is, `draw_text(p, "SCORE", m_font)`, and the id is good while the font is. A font
     * about to go converts to nothing: `font_id id = font::create(bios_font::cga_8x8)` does not
     * compile, as the font would be gone at the end of the line. The queries
     * (get_font_properties(), get_glyph_properties(), has_glyph()) take it the same way.
     *
     * There is no empty font: one moved from holds none, and anything else is made by create()
     * or at_size().
     * Code that has its font later holds a `std::optional <font>`.
     */
    class NEUTRINO_EXPORT font {
        public:
            /**
             * @brief A font built with a glyph_atlas_builder.
             *
             * Uploads the glyph pictures as a texture atlas and keeps the font and glyph
             * properties. Each glyph's id is taken as its Unicode code point; code points without
             * a glyph draw the glyph whose id is @c font_properties::default_glyph, when the font
             * has it.
             *
             * @throws std::runtime_error when the application is not ready.
             */
            [[nodiscard]] static font create(glyph_atlas&& glyphs,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::linear);

            /**
             * @brief A font whose glyph ids are not code points.
             *
             * @p mapping takes code points to the atlas's glyph ids; many code points may share a
             * glyph. Unmapped code points draw the glyph whose id is
             * @c font_properties::default_glyph, when the font has it. Glyphs the mapping does
             * not reach are kept (the default glyph may be one of them).
             *
             * @throws std::runtime_error when @p mapping names a glyph id the atlas does not
             *         have, or the application is not ready.
             */
            [[nodiscard]] static font create(glyph_atlas&& glyphs, const glyph_mapping& mapping,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::linear);

            /**
             * @brief Face @p face of a font file, decoded by the first registered decoder that
             *        recognises @p data: bitmap decoders first, then vector, then outline ones.
             *
             * Glyphs are white with coverage as alpha. Bitmap and vector fonts reach their glyphs
             * through the font's character set (CP437, Windows-1252, Latin-1); TrueType /
             * OpenType fonts through Unicode. Code points without a glyph draw the font's default
             * glyph (for TrueType / OpenType, '?').
             *
             * A scalable font keeps its face: at_size() draws it at other sizes, and the face is
             * freed with the last of them.
             *
             * @throws std::runtime_error when no decoder recognises the data (TrueType data with
             *         onyx_font built without TrueType support says so), the decoder fails, a
             *         scalable font has no positive @c pixel_size, a bitmap font is given another
             *         size than its own, or the application is not ready.
             */
            [[nodiscard]] static font create(std::span <const std::uint8_t> data, std::size_t face = 0,
                                             const font_options& options = {});

            /// @brief Face @p face of a bitmap font file, decoded by @p dec.
            /// @throws std::runtime_error when the decoder fails, @c options.pixel_size is
            ///         neither 0 nor the font's own, or the application is not ready.
            [[nodiscard]] static font create(std::span <const std::uint8_t> data, const bitmap_font_decoder& dec,
                                             std::size_t face = 0, const font_options& options = {});

            /// @brief A built-in BIOS font. Nearest-filtered unless told otherwise, as a bitmap
            ///        font file is: its glyphs are 1-bit, so text drawn at a scale stays crisp.
            /// @throws std::runtime_error when the application is not ready.
            [[nodiscard]] static font create(bios_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /// @brief A built-in XLIB font, nearest-filtered unless told otherwise, as a BIOS
            ///        font is.
            /// @throws std::runtime_error for a value that names no XLIB font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(xlib_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /**
             * @brief This font's face at another size: a new font with the same options, sharing
             *        the face, which stays while either does.
             *
             * @throws std::runtime_error when this font was not made from a scalable font file
             *         (bitmap fonts scale with @c text_params::scale) or was moved from,
             *         @p pixel_size is not positive, or the application is not ready.
             */
            [[nodiscard]] font at_size(float pixel_size) const;

            font(font&& other) noexcept;
            font& operator=(font&& other) noexcept;
            font(const font&) = delete;
            font& operator=(const font&) = delete;
            ~font();

            /// @brief The id the drawing calls take; good while this font is.
            operator font_id() const & noexcept;
            /// A font about to go gives no id: it would name a font already unregistered.
            operator font_id() const && = delete;
        private:
            explicit font(font_id id) noexcept;

            font_id m_id;
    };

    // ------------------------------------------------------------------------------------
    // Queries
    // ------------------------------------------------------------------------------------

    /// @brief The font's properties (line height, baseline, space advance, ...).
    /// @throws std::runtime_error for an unknown font: one that went, or an id no font gave.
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
}
