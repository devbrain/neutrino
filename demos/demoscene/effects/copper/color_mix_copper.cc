#include "coppers.hh"
#include "../../retrace_clock.hh"
#include "../../text_mode_canvas.hh"

#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief COPPER5 by Bas van Gaalen (1994), his "real-time color-mix-copper": three bars, red,
 *        green and blue, rise and fall on a sine, and mix where they cross.
 *
 * It keeps the text mode DOS left and rewrites DAC entry 0, the background and border colour,
 * on each of 350 scanlines from the vertical retrace: a bar is its channel's ramp, 64 scanlines
 * up and 64 down, with a grey line above the bars and one below. The DAC takes an entry's colour
 * at its third write: a line's red and green are written before the line, its blue in the
 * horizontal retrace after it, so the entry changes there, and a line's colour shows from the
 * next scanline on, the last's to the screen's end and the next frame's first. COPPER6, for slow
 * systems, is the same loop on 300 scanlines with a smaller sine, 86 + round(86 sin), and clears
 * all its lines each frame, so it has no grey lines. The text DOS left on the screen is not
 * known: the screen shows clear, as after CLS, the cursor blinking at its top left.
 */
class color_mix_copper final : public effect_base {
public:
    color_mix_copper();
    color_mix_copper(const color_mix_copper&) = delete;     // the retrace hook holds this
    color_mix_copper& operator=(const color_mix_copper&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line stab[t + 25n] + i: channel n = i, then 63 - i; stab[t] = 112 + 105·sin(2πt/255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER5: a red, a green and a blue bar 25 steps apart on one sine, written to DAC entry 0 "
               "on each scanline, mixing where they cross.";
    }

private:
    static constexpr int size = 350;        // the scanlines it sets
    static constexpr int step = 25;         // the bars' distance on the sine
    static constexpr int bars = 3;

    void movebars();

    std::array <std::uint8_t, 3 * size> m_pal{};
    std::array <int, 256> m_stab{};
    std::array <int, bars> m_bartab{};
    text_mode_canvas m_screen = text_mode_canvas::create(text_mode::vga_80x25);
    retrace_clock m_clock;
};

color_mix_copper::color_mix_copper() {
    for (int i = 0; i < bars; ++i) {
        m_bartab[static_cast <std::size_t>(i)] = step * i;
    }
    m_pal[3 * size - 6] = 50;
    m_pal[3 * size - 5] = 50;
    m_pal[3 * size - 4] = 50;
    m_pal[3] = 50;
    m_pal[4] = 50;
    m_pal[5] = 50;
    for (std::size_t i = 0; i < m_stab.size(); ++i) {
        const double angle = 2.0 * std::numbers::pi * static_cast <double>(i) / 255.0;
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * 105.0)) + 112;
    }
    m_screen.on_horizontal_retrace([this](text_mode_canvas& screen, int scanline) {
        // Scanline s shows line s - 1; the last line shows to the next frame's scanline 0.
        const int line = scanline == 0 || scanline > size ? size - 1 : scanline - 1;
        const std::size_t cc = static_cast <std::size_t>(3 * line);
        screen.set_dac_color(0, neutrino::from_vga6(m_pal[cc], m_pal[cc + 1], m_pal[cc + 2]));
    });
}

void color_mix_copper::movebars() {
    // Clears lines 2 to 346 and line 347's red and green: the grey lines stay, the rest was black.
    std::fill(m_pal.begin() + 6, m_pal.begin() + 6 + (3 * size - 13), std::uint8_t{0});
    for (std::size_t n = 0; n < bars; ++n) {
        const auto line = static_cast <std::size_t>(m_stab[static_cast <std::size_t>(m_bartab[n])]);
        const std::size_t top = n % 3 + 3 * line;
        for (std::size_t i = 0; i <= 63; ++i) {
            m_pal[top + 3 * i] = static_cast <std::uint8_t>(i);
        }
        for (std::size_t i = 0; i <= 63; ++i) {
            m_pal[top + 3 * 64 + 3 * i] = static_cast <std::uint8_t>(63 - i);
        }
        m_bartab[n] = 1 + m_bartab[n] % 255;
    }
}

void color_mix_copper::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        m_screen.vertical_retrace();
        movebars();
    }
}

void color_mix_copper::render(const neutrino::rect& viewport) {
    m_screen.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_color_mix_copper() {
    return std::make_unique <color_mix_copper>();
}

} // namespace demoscene
