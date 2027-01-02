#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"
#include "../text/cp437.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

// ---- the fonts ------------------------------------------------------------------------------

/// A DOS library's fonts: its name and years, the credit its files carry, its fonts' files in
/// the order of neutrino's enumeration of them, and how the font at an index is made.
struct font_library {
    std::string_view name;
    std::string_view credit; ///< '\n' between its lines, three at most
    std::span <const std::string_view> files;
    neutrino::font (*make)(std::size_t index);
};

constexpr std::array <std::string_view, 3> bios_files{
    "CGA 8x8", "EGA 8x14", "VGA 8x16"};

constexpr std::array <std::string_view, 9> xlib_files{
    "TINY4.FNT", "SMALTHIN.FNT", "FIXED6X8.FNT", "VAR6X8.FNT", "CRISP6X9.FNT", "VARSWISL.FNT", "VARSWISB.FNT",
    "MODERNB.FNT", "TIMPANI.FNT"};

constexpr std::array <std::string_view, 34> chen_files{
    "0606.FNT", "0608.FNT", "0808ART.FNT", "0808COM.FNT", "0808OLD.FNT", "0808ONE#.FNT", "0808SIM#.FNT",
    "0808SPC.FNT", "0808SPC2.FNT", "0812ONE.FNT", "0814ONE.FNT", "0912SYS.FNT", "0916COM.FNT", "0916COUR.FNT",
    "0916OLD.FNT", "0916ROM.FNT", "0916SYS.FNT", "1212SIM#.FNT", "1216ROM#.FNT", "1616BLD#.FNT", "1616CHN.FNT",
    "1616COM.FNT", "1616CUT.FNT", "1616GTH#.FNT", "1616HND.FNT", "1616LCD.FNT", "1616OLD.FNT", "1616ROM#.FNT",
    "1616SIM#.FNT", "1616SPC.FNT", "1616SPC2.FNT", "2424BLD.FNT", "2424ROM.FNT", "2424ROUD.FNT"};

// Cyest Graph keeps its fonts in one file, CYGRAPH.CSL; each goes by its constant.
constexpr std::array <std::string_view, 61> cygraph_files{
    "Alps10Font", "Georgianfont", "Alps7Font", "Alps8Font", "Alps9Font", "Antiquefont", "Font36", "Courierfont",
    "Blcksnsffont", "Blockfont", "Lcdfont", "Boldfont", "Alps11Font", "Bigseriffont", "Modernfont", "Ocrfont",
    "Cntdownfont", "Computerfont", "Futurefont", "Gaelicfont", "Font44", "Font8X10", "Alpsfont", "Cyrillicfont",
    "Alps6Font", "Scribblefont", "Scriptfont", "Script2Font", "Dragonfont", "Font30", "Sidefont", "Font3Q",
    "Similitefont", "Italicfont", "Font8X11Sns", "Sanseriffont", "Medievalfont", "Font8X8Thin", "Hollowfont",
    "Frankfrtfont", "Fresnofont", "Oldengfont", "Broadwayfont", "Hebrewfont", "Italicsfont", "Ittfont",
    "Superfont", "Greekfont", "Romanfont", "Thaifont", "Thinfont", "Hugefont", "Hylasfont", "Ocr2Font",
    "Smallfont", "Font8X14Thi", "Smalcapsfont", "Stretchfont", "Senaplfont", "Decofont", "Hearstfont"};

constexpr std::array <std::string_view, 24> grafx_files{
    "ANTIQUE.CHS", "ATRAX.CHS", "BOLD.CHS", "BROADWAY.CHS", "COMPUTER.CHS", "COURIER.CHS", "DESCENT.CHS",
    "DRAGON.CHS", "FRANKFRT.CHS", "FUTURE.CHS", "HOLLOW.CHS", "HYENA.CHS", "ITALIC.CHS", "LCD.CHS", "LITE.CHS",
    "LITTN2.CHS", "MEDIEVAL.CHS", "NEW.CHS", "OCR.CHS", "ROMAN.CHS", "SANS.CHS", "SCRIBBLE.CHS", "SCRIPT.CHS",
    "STAKKA.CHS"};

constexpr std::array <std::string_view, 7> spx_files{
    "STOP.SFN", "DEFSFN.SFN", "MONO8.SFN", "SCIFI.SFN", "WEST.SFN", "SYSF.SFN", "TINY.SFN"};

constexpr std::array <std::string_view, 1> pix2_files{
    "SMALL.FNT"};

const std::array <font_library, 7> libraries{{
    {"IBM PC BIOS (1981-1987)", "IBM's glyphs, from VileR's Ultimate\nOldschool PC Font Pack (int10h.org)",
     bios_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::bios_font>(i)); }},
    {"XLIB (1992-1993)", "Themie Gouthas' Mode X library,\nin the public domain",
     xlib_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::xlib_font>(i)); }},
    {"Jou-Nan Chen's programs (1994)", "Copyright (C) 1994 by Jou-Nan Chen",
     chen_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::chen_font>(i)); }},
    {"Cyest Graph 3.2 (1997)", "Copyright (c) 1997 Prana's PC.\nAll right reserved.",
     cygraph_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::cygraph_font>(i)); }},
    {"GrafX 1.4 (1996-1998)", "(c) 1996-1998 by Stefan Goehler,\nGermany",
     grafx_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::grafx_font>(i)); }},
    {"SPX Library 3.0 (1993)", "The SPX Library Copyright 1993\nScott D. Ramsay",
     spx_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::spx_font>(i)); }},
    {"Pix2 1.4.1 (1997)", "Copyright(c)1997, Jonathan Nicolas,\nEthan Brodsky, Jason Morriss,\nYuri Kirsanov",
     pix2_files, [](std::size_t i) { return neutrino::font::create(static_cast <neutrino::pix2_font>(i)); }},
}};

/// How many fonts the libraries have.
[[nodiscard]] std::size_t font_count() noexcept {
    std::size_t count = 0;
    for (const font_library& library : libraries) {
        count += library.files.size();
    }
    return count;
}

// ---- text as coverage -----------------------------------------------------------------------

/// How much of each pixel of a text its glyphs cover, from 0 (none) to 255 (all), row after row.
struct coverage_picture {
    neutrino::dim size{};
    std::vector <std::uint8_t> values;

    /// The cover at (@p x, @p y); 0 off the picture.
    [[nodiscard]] std::uint8_t at(int x, int y) const noexcept {
        if (x < 0 || y < 0 || x >= size.width || y >= size.height) {
            return 0;
        }
        return values[static_cast <std::size_t>(y) * static_cast <std::size_t>(size.width)
                      + static_cast <std::size_t>(x)];
    }
};

/// @p text in @p font as a coverage_picture of its layout box: the text drawn in white on black,
/// so that each pixel's red is its cover.
[[nodiscard]] coverage_picture text_coverage(std::string_view text, const neutrino::font& font) {
    coverage_picture out{neutrino::measure(text, font), {}};
    if (out.size.width == 0 || out.size.height == 0) {
        return out;
    }
    neutrino::image_builder <neutrino::image_kind::rgba> builder(out.size);
    builder.fill(neutrino::color(0, 0, 0, 255));
    neutrino::image picture = std::move(builder).build();
    neutrino::render_text(picture, {0, 0}, text, font);
    out.values.reserve(static_cast <std::size_t>(out.size.width) * static_cast <std::size_t>(out.size.height));
    for (int y = 0; y < out.size.height; ++y) {
        for (int x = 0; x < out.size.width; ++x) {
            const auto pixel = picture.get_pixel(x, y);
            if (!pixel) {
                throw std::runtime_error("dos_fonts: a pixel of the text could not be read");
            }
            out.values.push_back(pixel->r);
        }
    }
    return out;
}

/// Whether any pixel of @p mask is set.
[[nodiscard]] bool has_ink(const neutrino::bitmask& mask) {
    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            if (mask.get(x, y)) {
                return true;
            }
        }
    }
    return false;
}

// ---- the screen -----------------------------------------------------------------------------

// The palette: the background, the header's three colours, the rules, and two ramps of 32
// entries, each from the background to its ink.
constexpr std::uint8_t background = 0;
constexpr std::uint8_t library_colour = 1;
constexpr std::uint8_t font_colour = 2;
constexpr std::uint8_t credit_colour = 3;
constexpr std::uint8_t rule_colour = 4;
constexpr std::uint8_t table_ramp = 32;
constexpr std::uint8_t scroller_ramp = 64;
constexpr int ramp_steps = 31; // the entries after a ramp's first, the background's copy

constexpr neutrino::color background_rgb{0, 0, 40};

// Where things are: the header at the top, the font's characters under it, the scroller at the
// bottom, a rule between each.
constexpr int margin = 4;
constexpr int credit_top = 24;
constexpr int credit_line = 9;          // rows from a credit line to the next
constexpr int table_top = 56;
constexpr int table_bottom = 164;
constexpr int band_top = 168;
constexpr neutrino::rect table_area{0, table_top, screen_width, table_bottom - table_top};
constexpr neutrino::rect band_area{0, band_top, screen_width, screen_height - band_top};

constexpr float table_speed = 16.0f;    // pixels a second the characters go up, when they do not fit
constexpr int table_gap = 16;           // blank rows before they come round again
constexpr float scroller_speed = 60.0f; // pixels a second the scroller moves left
constexpr float hue_seconds = 8.0f;     // the scroller's ink goes round the hue wheel in this time

/// The ramp entry from @p first for a pixel @p cover of 255 covered; none for a pixel no glyph
/// covers enough to show.
[[nodiscard]] std::optional <std::uint8_t> ramp_entry(std::uint8_t first, std::uint8_t cover) noexcept {
    const int step = (ramp_steps * cover + 127) / 255;
    if (step == 0) {
        return std::nullopt;
    }
    return static_cast <std::uint8_t>(first + step);
}

/**
 * @brief The DOS fonts neutrino has built in, one at a time: its library, its credit, every
 *        character it draws, and a scroller in it.
 *
 * The characters are those of the CP437 bytes 1 to 255 that the font draws, in the order of the
 * PC's character table, its blanks left out; each line holds as many as fit, and lines too many
 * for their place go up and come round again. The scroller comes in from the right with the
 * font's file, its library and two lines of every letter, each character the font lacks left
 * out, so the digits-and-capitals fonts show only those, and 1616CHN its Chinese characters on
 * the lower-case codes.
 *
 * The screen is 320x200 of palette entries, which have no alpha. Each text is drawn once, white
 * on black, and the red of each pixel is how much the glyphs cover it, a from 0 to 255. On the
 * screen a pixel takes the entry 32 + round(31 a / 255) of a ramp of 32 entries that runs from
 * the background to the ink, so a pixel half covered shows halfway between the two. A bitmap
 * font covers its pixels whole or not at all, and shows in the ramp's last entry only; GrafX's
 * HYENA, whose pixels are greys, and its vector font LITTN2, antialiased, show the ramp's other
 * entries at their edges. The scroller's ramp is made again each frame for an ink that goes
 * round the hue wheel.
 *
 * The gallery's own. Left and Right step through the fonts, Up and Down to the first font of
 * the library before or after; R starts again at the first font.
 */
class dos_fonts final : public canvas_effect {
public:
    dos_fonts();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// Shows font @p index of library @p library, its pictures made anew.
    void show(std::size_t library, std::size_t index);
    /// The characters the font draws, as many a line as fit in the screen's width less its margins.
    [[nodiscard]] std::string character_table() const;
    /// The scroller's text: the font's file, its library and the letters, those the font lacks
    /// left out.
    [[nodiscard]] std::string scroller_text() const;
    /// The font's place among all the fonts, from 1.
    [[nodiscard]] std::size_t place() const noexcept;

    std::size_t m_library = 0;
    std::size_t m_index = 0;
    std::optional <neutrino::font> m_font;
    coverage_picture m_table;
    coverage_picture m_scroller;
    float m_shown_at = 0.0f; // time() when the font was shown
};

dos_fonts::dos_fonts() {
    canvas().set_palette_color(background, background_rgb);
    canvas().set_palette_color(library_colour, neutrino::color(255, 255, 85));
    canvas().set_palette_color(font_colour, neutrino::color(255, 255, 255));
    canvas().set_palette_color(credit_colour, neutrino::color(170, 170, 170));
    canvas().set_palette_color(rule_colour, neutrino::color(0, 0, 170));
    set_palette_gradient(canvas(), {{table_ramp, background_rgb}, {table_ramp + ramp_steps, {255, 255, 255}}});
    show(0, 0);
}

void dos_fonts::show(std::size_t library, std::size_t index) {
    m_library = library;
    m_index = index;
    m_font.emplace(libraries[library].make(index));
    m_table = text_coverage(character_table(), *m_font);
    m_scroller = text_coverage(scroller_text(), *m_font);
    m_shown_at = time();
}

std::string dos_fonts::character_table() const {
    constexpr int width = screen_width - 2 * margin;
    std::string table;
    std::string line;
    for (int b = 1; b < 256; ++b) {
        const auto byte = static_cast <std::uint8_t>(b);
        if (!neutrino::has_glyph(*m_font, from_cp437(byte))) {
            continue;
        }
        const std::string character = from_cp437(std::string(1, static_cast <char>(byte)));
        if (!has_ink(neutrino::text_mask(character, *m_font))) {
            continue; // a blank: the space, and the codes a font keeps empty
        }
        if (!line.empty() && neutrino::measure(line + character, *m_font).width > width) {
            table += line + '\n';
            line.clear();
        }
        line += character;
    }
    return table + line;
}

std::string dos_fonts::scroller_text() const {
    const std::string text = std::string(libraries[m_library].files[m_index]) + " from "
                             + std::string(libraries[m_library].name)
                             + "   THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG"
                             + "   the quick brown fox jumps over the lazy dog   0123456789";
    std::string out;
    for (const char c : text) {
        if (neutrino::has_glyph(*m_font, static_cast <unsigned char>(c))) {
            out += c;
        }
    }
    return out;
}

std::size_t dos_fonts::place() const noexcept {
    std::size_t before = 0;
    for (std::size_t l = 0; l < m_library; ++l) {
        before += libraries[l].files.size();
    }
    return before + m_index + 1;
}

void dos_fonts::step(float, const neutrino::input_snapshot& in) {
    const std::size_t count = libraries[m_library].files.size();
    if (in.pressed(neutrino::key::right)) {
        if (m_index + 1 < count) {
            show(m_library, m_index + 1);
        } else {
            show(cycle(m_library, libraries.size()), 0);
        }
    } else if (in.pressed(neutrino::key::left)) {
        if (m_index > 0) {
            show(m_library, m_index - 1);
        } else {
            const std::size_t library = cycle(m_library, libraries.size(), -1);
            show(library, libraries[library].files.size() - 1);
        }
    } else if (in.pressed(neutrino::key::down)) {
        show(cycle(m_library, libraries.size()), 0);
    } else if (in.pressed(neutrino::key::up)) {
        show(cycle(m_library, libraries.size(), -1), 0);
    } else if (in.pressed(neutrino::key::r)) {
        reset_time();
        show(0, 0);
    }
}

void dos_fonts::draw() {
    const float shown_for = time() - m_shown_at;
    const neutrino::color ink = hue_wheel(euler::mod(time() / hue_seconds, 1.0f));
    set_palette_gradient(canvas(), {{scroller_ramp, background_rgb}, {scroller_ramp + ramp_steps, ink}});
    canvas().clear(background);

    // The characters: still when they fit, else going up and coming round
    const int table_rows = m_table.size.height;
    const bool moves = table_rows > table_area.h;
    const int table_period = table_rows + table_gap;
    const int table_scroll = moves ? static_cast <int>(shown_for * table_speed) % table_period : 0;

    // The scroller: coming in from the right, gone at the left, then again
    const int scroller_period = m_scroller.size.width + screen_width;
    const int scrolled = static_cast <int>(shown_for * scroller_speed) % scroller_period;
    const int scroller_top = band_top + euler::max(0, (band_area.h - m_scroller.size.height) / 2);

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, table_area, [&](int x, int y) {
            const int row = moves ? (y - table_top + table_scroll) % table_period : y - table_top;
            return ramp_entry(table_ramp, m_table.at(x - margin, row));
        });
        shade_pixels(px, band_area, [&](int x, int y) {
            return ramp_entry(scroller_ramp, m_scroller.at(x + scrolled - screen_width, y - scroller_top));
        });
        fill_rows(px, table_top - 3, table_top - 2, rule_colour);
        fill_rows(px, band_top - 3, band_top - 2, rule_colour);
    }

    // The header: the library, the font and its place, the credit
    const font_library& library = libraries[m_library];
    canvas().draw_text(margin, 3, library.name, library_colour);
    canvas().draw_text(margin, 13, library.files[m_index], font_colour);
    const std::string counter = std::to_string(place()) + "/" + std::to_string(font_count());
    canvas().draw_text(screen_width - margin - 8 * static_cast <int>(counter.size()), 13, counter, font_colour);
    std::string_view credit = library.credit;
    for (int y = credit_top; !credit.empty(); y += credit_line) {
        const std::size_t end = credit.find('\n');
        canvas().draw_text(margin, y, credit.substr(0, end), credit_colour);
        credit = end == std::string_view::npos ? std::string_view{} : credit.substr(end + 1);
    }
}

const registration card{{
    .number = 65,
    .name = "Fonts of the DOS Era",
    .summary = "139 fonts of DOS libraries, one by one",
    .original_file = "the gallery's own, over the fonts of the IBM PC BIOS, XLIB, Jou-Nan Chen's programs, "
                     "Cyest Graph, GrafX, the SPX Library and Pix2 (1981-1998)",
    .author = "the gallery; the fonts IBM's, Themie Gouthas', Jou-Nan Chen's, Prana's PC's, Stefan Goehler's, "
              "Scott D. Ramsay's and Pix2's authors'",
    .math_formula = "entry = 32 + round(31 · a / 255), a how much of the pixel the glyphs cover, of 255",
    .description = "The DOS fonts neutrino has built in, one at a time: each one's library, credit and "
                   "characters, and a scroller in it, antialiased edges through a ramp of palette entries.",
    .controls_hint = "Left/Right: Font | Up/Down: Library | R: First Font",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <dos_fonts>();
    }}};

} // namespace

} // namespace demoscene
