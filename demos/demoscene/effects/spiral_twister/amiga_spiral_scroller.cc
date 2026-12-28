#include "spirals.hh"
#include "../../retrace_clock.hh"
#include "../../screen.hh"
#include "../../text_mode_canvas.hh"

#include <algorithm>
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
 * @brief SCR_SPRL by Bas van Gaalen (1995), his "spiral scroll - an oldy a-la Amiga": SPIRAL's
 *        glyph rows on a sine of 2 periods that moves a step a retrace, in mode 13h.
 *
 * Each retrace the rows move a column left and the next row of the 8x8 ROM font comes in at
 * column 319; the pixels the last retrace drew are cleared, the sine moves, and columns 0 to 311
 * are drawn, each its glyph row's 8 bits as 8 pixels from it on. Light cyan where the sine's
 * cosine is positive, cyan elsewhere. The first character is the text's length byte, 59: Pascal's
 * txt[0].
 */
class amiga_spiral_scroller final : public effect_base {
public:
    amiga_spiral_scroller();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x + i, s[(x + j) mod 255]) = row[x] bit 7-i ? (cos > 0 ? 11 : 3) : 0; s = 50 + 20·sin(4πn/255), "
               "j -= 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_SPRL: the Amiga-style spiral: glyph rows on a sine of 2 periods that moves a step a "
               "retrace, so the text twists as it scrolls.";
    }

private:
    void retrace();

    static constexpr std::string_view txt = " Howdy folks, this is a scroll like in the Amiga days...   ";

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);
    std::array <std::uint8_t, 256> m_stab{};
    std::array <std::uint8_t, 256> m_ctab{};
    std::array <std::uint8_t, 320> m_bitmap{};
    std::size_t m_txtidx = 0;               // Pascal's index: 0 is the length byte
    std::uint8_t m_j = 0;
    unsigned char m_ch = 0;
    int m_chrlin = 0;                       // the glyph row coming in
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    retrace_clock m_clock;
};

amiga_spiral_scroller::amiga_spiral_scroller() {
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * 4.0 * std::numbers::pi / 255.0;
        m_stab[i] = static_cast <std::uint8_t>(std::lround(std::sin(angle) * 20.0) + 50);
        m_ctab[i] = std::cos(angle) > 0.0 ? 11 : 3;         // light cyan, cyan
    }
}

void amiga_spiral_scroller::retrace() {
    if (m_chrlin == 0) {
        m_ch = m_txtidx == 0 ? static_cast <unsigned char>(txt.size())
                             : static_cast <unsigned char>(txt[m_txtidx - 1]);
        m_txtidx = 1 + m_txtidx % txt.size();
    }
    std::copy(m_bitmap.begin() + 1, m_bitmap.end(), m_bitmap.begin());
    m_bitmap[319] = m_font[static_cast <std::size_t>(m_ch) * 8 + static_cast <std::size_t>(m_chrlin)];
    const auto at = [this](std::size_t x) { return (x + m_j) % 255; };
    WITH_PIXELS(m_canvas, px) {
        for (std::size_t x = 0; x <= 319 - 8; ++x) {
            const auto row = px.row(m_stab[at(x)]);
            for (std::size_t i = 0; i <= 7; ++i) {
                row[x + i] = 0;
            }
        }
        --m_j;
        for (std::size_t x = 0; x <= 319 - 8; ++x) {
            const auto row = px.row(m_stab[at(x)]);
            for (std::size_t i = 0; i <= 7; ++i) {
                row[x + i] = ((m_bitmap[x] << i) & 128) == 128 ? m_ctab[at(x)] : std::uint8_t{0};
            }
        }
    }
    m_chrlin = (m_chrlin + 1) % 8;
}

void amiga_spiral_scroller::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        retrace();
    }
}

void amiga_spiral_scroller::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_amiga_spiral_scroller() {
    return std::make_unique <amiga_spiral_scroller>();
}

} // namespace demoscene
