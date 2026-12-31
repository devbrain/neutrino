#include "../gallery/effects.hh"
#include "../pictures/slide_font.hh"
#include "../screen/display.hh"
#include "../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr int columns = 320;
constexpr int lines = 101;                  // the crawl's lines, on screen rows 90 to 190
constexpr int top_row = 90;
constexpr int ring_rows = 190;              // the text's rows, a ring
constexpr int plot_ahead = 185;             // rows past the scroll position a new row of text goes
constexpr int glyph_width = 24;             // of the font's cells of 32x32, the 24 pixels it copies
constexpr int cell_size = 32;
constexpr int cells_a_row = 10;             // the font picture's cells across
constexpr int text_columns = 13;

// The rows each line skips past the one after the line above's: the plane's perspective
constexpr std::array <int, lines> skips{
    2, 1, 2, 2, 1, 1, 2, 2, 1, 1, 2, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1,
    0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0};

// "This is a Star Wars scroller!!!", between lines of spaces
constexpr std::array <std::string_view, 5> text{
    "             ", " DETTE ER EN ", "  STARWARS-  ", " SCROLLER!!! ", "             "};
constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!.?:-()*,`/ ";

/// A character's cell in the font: its place in the alphabet, or the first's for one not in it.
int glyph_of(char c) {
    const std::size_t at = alphabet.find(c);
    return at == std::string_view::npos ? 0 : static_cast <int>(at);
}

/// A line of the crawl: the first pixel it draws on its row, and for each pixel from there the
/// ring's column it shows.
struct crawl_line {
    int first = 0;
    std::vector <int> sources;
};

/**
 * @brief STARWAR2 by Bjarke Viksoe (1994): a text crawl going away from the viewer, as in Star
 *        Wars' opening, in SLIDE's dripping font.
 *
 * The program keeps the text in a ring of 190 rows of 320 pixels and draws it on 101 lines, from
 * screen row 90 to 190, each a row of the ring scaled across: line i spans the pixels from 104 − i
 * to 215 + i, pixel x showing the ring's column Round(a), a going up from 0 by 319 / (111 + 2i) a
 * pixel, so the plane widens toward the viewer. Line i shows the ring's row s + i + p₀ + ... + p_i,
 * the p a table of 0, 1 and 2 that thins the rows out toward the top, and adds 8·(31 − ⌊i/4⌋) to
 * the font's colours 0 to 6, choosing one of 32 copies of its palette: lines 4n to 4n + 3 show the
 * copy (1 + n)/32 as bright, rounded. Each pass the scroll position s goes on a row, and the
 * program puts the next row of the text 185 rows past it: 13 characters of 24 pixels, the left 24
 * of the font's cells of 32x32, a row of the five lines of text each pass, so each takes 32 passes;
 * a character not in its alphabet shows as its A. It drew through mode 13h unchained a plane at a
 * time, a line's pixels of a plane as words, leaving out an odd last one; those all show the ring's
 * columns 311 to 319, which stay black as every line of the text ends in a space, so here every
 * pixel is drawn. Its Reals are doubles here, which round the same: the scale's steps come no
 * nearer than 10^-3 to a half, and the palette's products, halves among them, are exact in both.
 * Its timer, counting seven ticks of 2.19 ms from a retrace, missed the next of a 70 Hz display, so
 * it waited for every other one: a pass every two retraces. It drew on one page while it showed the
 * other. The program ran until Esc; here it runs until the card is left.
 */
class star_wars_scroller_effect final : public screen_effect {
public:
    star_wars_scroller_effect();

private:
    void frame() override;
    void draw();
    void put_text_row();

    std::array <crawl_line, lines> m_lines{};
    std::vector <std::uint8_t> m_ring;      // ring_rows rows of columns pixels
    int m_scroll = 0;                       // s, the ring's row line 0 counts from
    int m_glyph_row = 0;                    // the row of the line of text it put last
    int m_text_line = 0;
    bool m_second_retrace = false;          // the pass's first retrace has come
};

star_wars_scroller_effect::star_wars_scroller_effect()
    : screen_effect(mode_13h),
      m_ring(static_cast <std::size_t>(ring_rows * columns), 0) {
    double x1 = 104.0;
    double x2 = 215.0;
    for (crawl_line& line : m_lines) {
        line.first = static_cast <int>(std::lround(x1));
        const int last = static_cast <int>(std::lround(x2));
        const double step = 319.0 / (x2 - x1);
        double a = 0.0;
        for (int x = line.first; x <= last; ++x) {
            line.sources.push_back(static_cast <int>(std::lround(a)));
            a += step;
        }
        x1 -= 1.0;
        x2 += 1.0;
    }
    const picture& font = slide_font();
    // The font's eight colours in the DAC's 6 bits, colour 0 black, each in 32 copies, the n-th
    // (32 − n)/32 as bright
    for (int copy = 0; copy < 32; ++copy) {
        const double brightness = 1.0 - copy / 32.0;
        for (int c = 0; c < 8; ++c) {
            const dac_color f = to_dac_color(font.palette[static_cast <std::size_t>(c)]);
            const auto scaled = [&](int v) {
                return c == 0 ? 0 : static_cast <int>(std::lround(v * brightness));
            };
            screen().set_palette_color(copy * 8 + c, dac_color(scaled(f.r), scaled(f.g), scaled(f.b)));
        }
    }
}

void star_wars_scroller_effect::frame() {
    m_second_retrace = !m_second_retrace;
    if (!m_second_retrace) {
        return;
    }
    draw();
    put_text_row();
}

void star_wars_scroller_effect::draw() {
    int row = m_scroll;
    for (int i = 0; i < lines; ++i) {
        row += skips[static_cast <std::size_t>(i)];
        if (row >= ring_rows) {
            row -= ring_rows;
        }
        const auto shade = static_cast <std::uint8_t>(8 * (31 - i / 4));
        const crawl_line& line = m_lines[static_cast <std::size_t>(i)];
        const auto out = screen().row(top_row + i);
        const std::uint8_t* in = m_ring.data() + static_cast <std::size_t>(row * columns);
        for (std::size_t k = 0; k < line.sources.size(); ++k) {
            out[static_cast <std::size_t>(line.first) + k] =
                static_cast <std::uint8_t>(in[static_cast <std::size_t>(line.sources[k])] + shade);
        }
        row = row + 1 == ring_rows ? 0 : row + 1;
    }
}

void star_wars_scroller_effect::put_text_row() {
    m_scroll = m_scroll + 1 == ring_rows ? 0 : m_scroll + 1;
    const int row = (m_scroll + plot_ahead) % ring_rows;
    if (++m_glyph_row == cell_size) {
        m_glyph_row = 0;
        m_text_line = (m_text_line + 1) % static_cast <int>(text.size());
    }
    const picture& font = slide_font();
    std::uint8_t* out = m_ring.data() + static_cast <std::size_t>(row * columns);
    const std::string_view words = text[static_cast <std::size_t>(m_text_line)];
    for (int k = 0; k < text_columns; ++k) {
        const int glyph = glyph_of(words[static_cast <std::size_t>(k)]);
        const int y = glyph / cells_a_row * cell_size + m_glyph_row;
        const int x = glyph % cells_a_row * cell_size;
        const std::uint8_t* in = font.pixels.data() + static_cast <std::size_t>(y * font.width + x);
        std::copy_n(in, glyph_width, out + static_cast <std::size_t>(k * glyph_width));
    }
}

const registration card{{
    .number = 60,
    .name = "Star Wars Scroller",
    .original_file = "STARWAR2.PAS (Bjarke Viksoe, 1994)",
    .author = "Bjarke Viksoe; font by SLIDE",
    .math_formula = "line i: x_src = round((x − 104 + i)·319 / (111 + 2i)), row = s + i + Σ_{k≤i} p_k mod 190; "
                    "brightness (floor(i/4) + 1)/32",
    .description = "A text crawl going away from the viewer, \"DETTE ER EN STARWARS-SCROLLER!!!\" in SLIDE's dripping "
                   "font, each line a row of a ring of text scaled wider and brighter toward the viewer.",
    .controls_hint = "",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <star_wars_scroller_effect>();
    }}};

} // namespace

} // namespace demoscene
