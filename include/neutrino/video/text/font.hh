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
     * @brief The id of a registered @ref neutrino::font "font": what the drawing, layout and UI
     *        calls take. A font converts to it, and it is good while that font is.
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
     * @brief The 34 fonts of Jou-Nan Chen's VGA and SuperVGA programs for DOS (1994), named by
     *        style and size, in Code Page 437.
     *
     * A # in a file name marks a proportional font. The four fonts of the digits and the capitals,
     * and 1616CHN, get a space as wide as the font. 1616CHN's 45 Chinese characters, Chen's name
     * 陳洲男 among them, take the codes 97 to 141 his font viewer gave them. Chen's notes ask that
     * his copyright be written where his data is used: "Copyright (C) 1994 by Jou-Nan Chen".
     */
    enum class chen_font {
        small_6x6,      ///< 0606.FNT: fixed, codes 32 to 127
        small_6x8,      ///< 0608.FNT: fixed, codes 32 to 127
        art_8x8,        ///< 0808ART.FNT: fixed, codes 32 to 127
        computer_8x8,   ///< 0808COM.FNT: fixed, codes 32 to 127
        old_8x8,        ///< 0808OLD.FNT: fixed, codes 32 to 127
        thin_8x8,       ///< 0808ONE#.FNT: proportional, one-pixel strokes, codes 32 to 127
        simple_8x8,     ///< 0808SIM#.FNT: proportional, codes 32 to 127
        space_8x8,      ///< 0808SPC.FNT: fixed, codes 32 to 127
        space2_8x8,     ///< 0808SPC2.FNT: fixed, codes 32 to 127
        thin_8x12,      ///< 0812ONE.FNT: fixed, one-pixel strokes, codes 32 to 127
        thin_8x14,      ///< 0814ONE.FNT: fixed, one-pixel strokes, codes 32 to 127
        system_9x12,    ///< 0912SYS.FNT: fixed, Code Page 437's 256 codes
        computer_9x16,  ///< 0916COM.FNT: fixed, codes 32 to 127
        courier_9x16,   ///< 0916COUR.FNT: fixed, codes 32 to 127
        old_9x16,       ///< 0916OLD.FNT: fixed, codes 32 to 127
        roman_9x16,     ///< 0916ROM.FNT: fixed, Code Page 437's 256 codes
        system_9x16,    ///< 0916SYS.FNT: fixed, Code Page 437's 256 codes
        simple_12x12,   ///< 1212SIM#.FNT: proportional, codes 32 to 127
        roman_12x16,    ///< 1216ROM#.FNT: proportional, codes 32 to 127
        bold_16x16,     ///< 1616BLD#.FNT: proportional, codes 32 to 127
        chinese_16x16,  ///< 1616CHN.FNT: fixed, 45 Chinese characters on codes 97 to 141, and a space
        computer_16x16, ///< 1616COM.FNT: fixed, codes 32 to 127
        cut_16x16,      ///< 1616CUT.FNT: fixed, codes 32 to 127
        gothic_16x16,   ///< 1616GTH#.FNT: proportional, codes 32 to 127
        hand_16x16,     ///< 1616HND.FNT: fixed, codes 32 to 127
        lcd_16x16,      ///< 1616LCD.FNT: fixed, the digits, the capitals and a space
        old_16x16,      ///< 1616OLD.FNT: fixed, codes 32 to 127
        roman_16x16,    ///< 1616ROM#.FNT: proportional, codes 32 to 127
        simple_16x16,   ///< 1616SIM#.FNT: proportional, codes 32 to 127
        space_16x16,    ///< 1616SPC.FNT: fixed, codes 32 to 127
        space2_16x16,   ///< 1616SPC2.FNT: fixed, codes 32 to 127
        bold_24x24,     ///< 2424BLD.FNT: fixed, the digits, the capitals and a space
        roman_24x24,    ///< 2424ROM.FNT: fixed, the digits, the capitals and a space
        round_24x24     ///< 2424ROUD.FNT: fixed, the digits, the capitals and a space
    };

    /**
     * @brief 61 fonts of Cyest Graph 3.2, the VESA graphics unit of Prana's PC's Cyest Desk (1997),
     *        named after its constants, in Code Page 437.
     *
     * 8 pixels wide but two, which draw 7 columns and move by 6. The cyrillic, greek, hebrew and
     * thai fonts draw their letters on the Latin letters' codes. "Copyright (c) 1997 Prana's PC.
     * All right reserved."
     */
    enum class cygraph_font {
        alps10,      ///< Alps10Font: 8 wide, 10 rows
        georgian,    ///< Georgianfont: 8 wide, 14 rows
        alps7,       ///< Alps7Font: 8 wide, 7 rows
        alps8,       ///< Alps8Font: 8 wide, 8 rows
        alps9,       ///< Alps9Font: 8 wide, 9 rows
        antique,     ///< Antiquefont: 8 wide, 14 rows
        font36,      ///< Font36: 8 wide, 11 rows
        courier,     ///< Courierfont: 8 wide, 14 rows
        blcksnsf,    ///< Blcksnsffont: 8 wide, 10 rows
        block,       ///< Blockfont: 8 wide, 14 rows
        lcd,         ///< Lcdfont: 8 wide, 14 rows
        bold,        ///< Boldfont: 8 wide, 14 rows
        alps11,      ///< Alps11Font: 8 wide, 11 rows
        bigserif,    ///< Bigseriffont: 8 wide, 14 rows
        modern,      ///< Modernfont: 8 wide, 16 rows
        ocr,         ///< Ocrfont: 8 wide, 14 rows
        cntdown,     ///< Cntdownfont: 8 wide, 14 rows
        computer,    ///< Computerfont: 8 wide, 14 rows
        future,      ///< Futurefont: 8 wide, 14 rows
        gaelic,      ///< Gaelicfont: 8 wide, 14 rows
        font44,      ///< Font44: 8 wide, 9 rows
        font8x10,    ///< Font8X10: 8 wide, 10 rows
        alps,        ///< Alpsfont: 8 wide, 14 rows
        cyrillic,    ///< Cyrillicfont: 8 wide, 14 rows
        alps6,       ///< Alps6Font: 8 wide, 6 rows
        scribble,    ///< Scribblefont: 8 wide, 16 rows
        script,      ///< Scriptfont: 8 wide, 14 rows
        script2,     ///< Script2Font: 8 wide, 14 rows
        dragon,      ///< Dragonfont: 8 wide, 16 rows
        font30,      ///< Font30: 8 wide, 13 rows
        side,        ///< Sidefont: 8 wide, 10 rows
        font3q,      ///< Font3Q: 8 wide, 12 rows
        similite,    ///< Similitefont: 8 wide, 14 rows
        italic,      ///< Italicfont: 8 wide, 14 rows
        font8x11sns, ///< Font8X11Sns: 8 wide, 11 rows
        sanserif,    ///< Sanseriffont: 8 wide, 14 rows
        medieval,    ///< Medievalfont: 8 wide, 14 rows
        font8x8thin, ///< Font8X8Thin: 6 wide, 8 rows, 7 columns drawn
        hollow,      ///< Hollowfont: 8 wide, 14 rows
        frankfrt,    ///< Frankfrtfont: 8 wide, 14 rows
        fresno,      ///< Fresnofont: 8 wide, 14 rows
        oldeng,      ///< Oldengfont: 8 wide, 14 rows
        broadway,    ///< Broadwayfont: 8 wide, 14 rows
        hebrew,      ///< Hebrewfont: 8 wide, 14 rows
        italics,     ///< Italicsfont: 8 wide, 14 rows
        itt,         ///< Ittfont: 8 wide, 14 rows
        super,       ///< Superfont: 8 wide, 8 rows
        greek,       ///< Greekfont: 8 wide, 14 rows
        roman,       ///< Romanfont: 8 wide, 14 rows
        thai,        ///< Thaifont: 8 wide, 14 rows
        thin,        ///< Thinfont: 8 wide, 14 rows
        huge,        ///< Hugefont: 8 wide, 16 rows
        hylas,       ///< Hylasfont: 8 wide, 14 rows
        ocr2,        ///< Ocr2Font: 8 wide, 14 rows
        small_font,  ///< Smallfont: 6 wide, 6 rows, 7 columns drawn
        font8x14thi, ///< Font8X14Thi: 8 wide, 14 rows
        smalcaps,    ///< Smalcapsfont: 8 wide, 14 rows
        stretch,     ///< Stretchfont: 8 wide, 14 rows
        senapl,      ///< Senaplfont: 8 wide, 14 rows
        deco,        ///< Decofont: 8 wide, 16 rows
        hearst       ///< Hearstfont: 8 wide, 16 rows
    };

    /**
     * @brief The 24 fonts of GrafX 1.4, Stefan Goehler's VESA graphics unit for Turbo Pascal
     *        (1996-1998), named after their files, in Code Page 437.
     *
     * 22 are 8 x 16 and move by 9. HYENA's pixels are grey levels, drawn as coverage: its text is
     * antialiased. LITTN2, "Small Font", is a vector font, made at its native size, 28 pixels,
     * where a capital is 18 tall; font::at_size() makes it at others. "(c) 1996-1998 by Stefan
     * Goehler, Germany".
     */
    enum class grafx_font {
        antique,  ///< ANTIQUE.CHS
        atrax,    ///< ATRAX.CHS
        bold,     ///< BOLD.CHS
        broadway, ///< BROADWAY.CHS
        computer, ///< COMPUTER.CHS
        courier,  ///< COURIER.CHS
        descent,  ///< DESCENT.CHS
        dragon,   ///< DRAGON.CHS
        frankfrt, ///< FRANKFRT.CHS
        future,   ///< FUTURE.CHS
        hollow,   ///< HOLLOW.CHS
        hyena,    ///< HYENA.CHS: 8-bit, grey levels
        italic,   ///< ITALIC.CHS
        lcd,      ///< LCD.CHS
        lite,     ///< LITE.CHS
        littn2,   ///< LITTN2.CHS: the vector font
        medieval, ///< MEDIEVAL.CHS
        new_font, ///< NEW.CHS
        ocr,      ///< OCR.CHS
        roman,    ///< ROMAN.CHS
        sans,     ///< SANS.CHS
        scribble, ///< SCRIBBLE.CHS
        script,   ///< SCRIPT.CHS
        stakka    ///< STAKKA.CHS
    };

    /**
     * @brief The seven fonts of the SPX Library 3.0's font demo, Scott D. Ramsay's VGA game
     *        library for Turbo Pascal (1993), named after their files, in Code Page 437.
     *
     * Drawn as masks: SCIFI's shades are not kept. "The SPX Library Copyright 1993 Scott D.
     * Ramsay".
     */
    enum class spx_font {
        stop,   ///< STOP.SFN: 5 rows, the digits, the capitals and the small letters
        defsfn, ///< DEFSFN.SFN: up to 6 rows, codes 1 to 122
        mono8,  ///< MONO8.SFN: 8 rows, codes 33 to 126
        scifi,  ///< SCIFI.SFN: 8 rows, shaded, codes 33 to 126
        west,   ///< WEST.SFN: 7 rows, codes 33 to 125
        sysf,   ///< SYSF.SFN: 6 rows, codes 33 to 125
        tiny    ///< TINY.SFN: 4 rows, codes 33 to 125
    };

    /**
     * @brief Pix2 1.4.1's font SMALL.FNT, a VGA game library for Turbo Pascal (1997): most
     *        letters 3 x 5, in Code Page 437. "Copyright(c)1997, Jonathan Nicolas, Ethan Brodsky,
     *        Jason Morriss, Yuri Kirsanov".
     */
    enum class pix2_font {
        small_font  ///< SMALL.FNT; small is a macro of Windows' headers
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

            /// @brief A built-in font of Jou-Nan Chen's, nearest-filtered unless told otherwise, as
            ///        a BIOS font is.
            /// @throws std::runtime_error for a value that names no Chen font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(chen_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /// @brief A built-in Cyest Graph font, nearest-filtered unless told otherwise.
            /// @throws std::runtime_error for a value that names no Cyest Graph font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(cygraph_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /// @brief A built-in GrafX font, nearest-filtered unless told otherwise. LITTN2 is a
            ///        scalable font, at 28 pixels: at_size() makes it at others.
            /// @throws std::runtime_error for a value that names no GrafX font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(grafx_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /// @brief A built-in SPX Library font, nearest-filtered unless told otherwise.
            /// @throws std::runtime_error for a value that names no SPX font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(spx_font which,
                                             atlas_texture_format format = atlas_texture_format::automatic,
                                             texture_filter filter = texture_filter::nearest);

            /// @brief Pix2's built-in font, nearest-filtered unless told otherwise.
            /// @throws std::runtime_error for a value that names no Pix2 font, or when the
            ///         application is not ready.
            [[nodiscard]] static font create(pix2_font which,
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
