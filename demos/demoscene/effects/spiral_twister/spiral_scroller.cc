#include "spirals.hh"
#include "../../retrace_clock.hh"
#include "../../screen.hh"
#include "../../text_mode_canvas.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief SPIRAL by Bas van Gaalen (1994): a scroll text whose glyph rows stand side by side on
 *        a still sine of 2.5 periods, in mode 13h.
 *
 * Each retrace the rows move a column left and the next row of the 8x8 ROM font comes in at
 * column 320; columns 1 to 312 are drawn, each its glyph row's 8 bits as 8 pixels from it on, on
 * scanline 146 + sin, so a column's pixels are covered by the next columns' where the sine is
 * flat. Light cyan where the sine's cosine is positive, cyan elsewhere. The text's last
 * character is never shown: the program starts over one before it.
 */
class spiral_scroller final : public effect_base {
public:
    spiral_scroller();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x + k, 146 + s[x]) = row[x] bit 7-k ? (cos ≤ 0 ? 3 : 11) : 0; s[x] = 22 + 22·sin(5πx/320)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SPIRAL: a scroll text's glyph rows side by side on a still sine of 2.5 periods, each 8 pixels "
               "wide, cyan or light cyan by the cosine's sign.";
    }

private:
    void retrace();

    static constexpr int amp = 22;
    static constexpr std::string_view scr_txt = "HOWDY FOLKS, THIS SEEMS TO WORK...         ";

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);
    std::array <int, 321> m_sin_tab{};
    std::array <std::uint8_t, 321> m_chr_tab{};
    std::array <std::uint8_t, 321> m_col_tab{};
    std::size_t m_txt_pos = 1;              // the character coming in, counted from 1
    int m_i = 0;                            // its glyph row coming in
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    retrace_clock m_clock;
};

spiral_scroller::spiral_scroller() {
    constexpr double step = 5.0 * std::numbers::pi / 320.0;
    for (std::size_t i = 0; i <= 320; ++i) {
        const double angle = static_cast <double>(i) * step;
        m_sin_tab[i] = static_cast <int>(std::lround(std::sin(angle) * amp)) + amp;
        // cos <= 0 from a quarter period to three quarters, ends included: exactly, as the
        // formula has it, where a double would leave the cosine a hair above 0
        const int phase = static_cast <int>(i) * 5 % 640;
        m_col_tab[i] = phase >= 160 && phase <= 480 ? 3 : 11;  // cyan, light cyan
    }
}

void spiral_scroller::retrace() {
    const auto character = static_cast <unsigned char>(scr_txt[m_txt_pos - 1]);
    for (std::size_t j = 0; j < 320; ++j) {
        m_chr_tab[j] = m_chr_tab[j + 1];
    }
    m_chr_tab[320] = m_font[static_cast <std::size_t>(8 * character + m_i)];
    WITH_PIXELS(m_canvas, px) {
        for (std::size_t j = 1; j <= 312; ++j) {
            const auto row = px.row(190 - 2 * amp + m_sin_tab[j]);
            for (std::size_t k = 0; k <= 7; ++k) {
                row[j + k] = (m_chr_tab[j] & (128u >> k)) != 0 ? m_col_tab[j] : std::uint8_t{0};
            }
        }
    }
    if (++m_i == 8) {
        m_i = 0;
        if (++m_txt_pos == scr_txt.size()) {
            m_txt_pos = 1;
        }
    }
}

void spiral_scroller::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        retrace();
    }
}

void spiral_scroller::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_spiral_scroller() {
    return std::make_unique <spiral_scroller>();
}

} // namespace demoscene
