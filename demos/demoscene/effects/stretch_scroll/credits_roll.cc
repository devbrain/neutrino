#include "stretchers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A credits scroll: the text drawn a pixel row at a time at the foot of the screen, and the
 *        whole screen moved up a row each retrace.
 *
 * Each retrace every row of the 256x256 screen moves up by one, the last keeping its pixels, and
 * the next row of the current line's 8x8 glyphs is drawn on the second last row, each lit pixel in
 * entry 32 + line + row + column, among the BIOS palette's hues, so the colours shift with the
 * line, the row and the column. After a line's 8 rows comes the next, around the 45 lines. The
 * screen is Mode Q, the VGA chained at 256x256, whose timing spreads it over the display.
 *
 * Port notes: SCR_UP by Bas van Gaalen, his "plain and simple" credits scroll. It centres a line
 * one character to the right of the middle, its first character drawn at its second's place.
 * Enter starts it again.
 */
class credits_roll final : public screen_effect {
public:
    credits_roll();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel (x, 254) = 32 + line + row + column, then every row ← the row below it";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_UP: a credits scroll rising up a 256x256 Mode Q screen in the BIOS palette's hues.";
    }

private:
    static constexpr int size = mode_q.size.width;
    static constexpr int lines = 45;
    static constexpr std::array <std::string_view, lines> credits{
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

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void start();

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
    std::size_t m_line = 0;
    glyph_cursor m_row;        // the row of the line's glyphs coming in
    bool m_drawn = false;      // this retrace's row is on the screen, its move up still to come
};

credits_roll::credits_roll()
    : screen_effect(mode_q, frame_start::keep) {
    start();
}

void credits_roll::start() {
    screen().clear();
    m_line = 0;
    m_row.restart();
    m_drawn = false;
}

void credits_roll::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

// A pass of the loop: the move up after the retrace before, then the next row.
void credits_roll::frame() {
    const auto pixels = screen().pixels();
    if (m_drawn) {
        scroll_left(pixels, size);
        if (m_row.advance()) {
            m_line = (1 + m_line) % lines;
        }
    }
    const std::string_view line = credits[m_line];
    const auto length = static_cast <int>(line.size());
    // the row of the line's glyphs coming in on the second last row, its first character 8
    // pixels in; SCR_UP writes it at offset $FE00, 254 rows of 256 down
    constexpr int second_last_row_offset = (size - 2) * size;
    for (int i = 1; i <= length; ++i) {
        const auto c = static_cast <unsigned char>(line[static_cast <std::size_t>(i - 1)]);
        for (int j = 0; j <= 7; ++j) {
            if (m_font.lit(c, m_row.column(), j)) {
                const int at = second_last_row_offset + i * 8 + centred(size, 8 * length) + j;
                const auto hue = 32 + m_line + static_cast <std::size_t>(m_row.column() + j);
                pixels[static_cast <std::size_t>(at)] = static_cast <std::uint8_t>(hue);
            }
        }
    }
    m_drawn = true;
}

} // namespace

std::unique_ptr <effect_base> make_credits_roll() {
    return std::make_unique <credits_roll>();
}

} // namespace demoscene
