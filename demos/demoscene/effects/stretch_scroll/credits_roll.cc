#include "stretchers.hh"
#include "../../retrace_clock.hh"
#include "../../text_mode_canvas.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief SCR_UP by Bas van Gaalen, his "plain and simple" credits scroll: 45 lines of text in the
 *        BIOS's 8x8 font rising up a Mode Q screen, the VGA chained at 256x256, a pixel a retrace,
 *        each pixel of a glyph in the BIOS palette's hues, which move on with the line, the row
 *        and the column.
 *
 * Each retrace it draws the next row of the current line's glyphs on the screen's second last
 * row, then moves every row up by one, the last one staying as well. It centres a line one character to the right
 * of the middle, its first character drawn at its second's place. The 256x256 screen fills the
 * display, as the mode's timing spreads it. The program ran until a key; Enter ends it, and it
 * starts again.
 */
class credits_roll final : public effect_base {
public:
    credits_roll();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel (x, 254) = 32 + line + row + column, then every row ← the row below it";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_UP: a credits scroll rising up a 256x256 Mode Q screen in the BIOS palette's hues.";
    }

private:
    static constexpr int size = 256;
    static constexpr int lines = 45;
    static constexpr std::array <std::string_view, lines> txt{
        "This is a credits-scroll", "in mode-q: 256x256x256.", "That's a chained mode, with",
        "a lineair addressing sceme.", "The graphics-screen is", "initialized in the unit",
        "umodeq. It's enclosed in the", "next message (I hope).", "", "",
        "and so the credits go to", "", "",
        "...Bas van Gaalen...", "", "",
        "Btw: this is quite lame:", "not even a hardware-scroll!", "But it's just to show the",
        "nice overscan-mode...", "",
        "Uuuhm, can someone supply", "some shit, to fill up this", "text?", "",
        "Oyeah, before I forget,", "mode-q is a tweaked mode,", "and it plays a bit with the",
        "VGA-registers!", "So again: I won't take any", "responsebilty for this code!",
        "It works fine on my ET-4000.", "", "", "",
        "", "", "", "", "", "", "", "", "", ""};

    void start();
    void frame();

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);
    std::array <std::uint8_t, size * size> m_memory{};
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create({size, size});
    retrace_clock m_clock;
    std::size_t m_txtidx = 0;
    int m_slidx = 0;
    bool m_drawn = false;      // this retrace's row is on the screen, its move up still to come
};

credits_roll::credits_roll() {
    m_canvas.set_palette(neutrino::vga_palette());
    start();
}

void credits_roll::start() {
    m_memory.fill(0);
    m_txtidx = 0;
    m_slidx = 0;
    m_drawn = false;
}

// A pass of the loop: the move up after the retrace before, then the next row.
void credits_roll::frame() {
    if (m_drawn) {
        std::copy(m_memory.begin() + size, m_memory.end(), m_memory.begin());
        m_slidx = (1 + m_slidx) % 8;
        if (m_slidx == 0) {
            m_txtidx = (1 + m_txtidx) % lines;
        }
    }
    const std::string_view line = txt[m_txtidx];
    const auto length = static_cast <int>(line.size());
    for (int i = 1; i <= length; ++i) {
        const auto c = static_cast <unsigned char>(line[static_cast <std::size_t>(i - 1)]);
        const auto glyph = static_cast <std::size_t>(c);
        for (int j = 0; j <= 7; ++j) {
            if (((m_font[glyph * 8 + static_cast <std::size_t>(m_slidx)] << j) & 128) != 0) {
                const int at = 0xfe00 + i * 8 + (256 - 8 * length) / 2 + j;
                const auto hue = 32 + m_txtidx + static_cast <std::size_t>(m_slidx + j);
                m_memory[static_cast <std::size_t>(at)] = static_cast <std::uint8_t>(hue);
            }
        }
    }
    m_drawn = true;
}

void credits_roll::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        frame();
    }
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void credits_roll::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < size; ++y) {
            const auto row = px.row(y);
            std::copy_n(m_memory.begin() + y * size, size, row.begin());
        }
    }
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_credits_roll() {
    return std::make_unique <credits_roll>();
}

} // namespace demoscene
