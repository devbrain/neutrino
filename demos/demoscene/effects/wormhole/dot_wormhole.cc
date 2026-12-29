#include "wormholes.hh"
#include "../../bas_3d.hh"
#include "../../bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief WORMHOL1 by Bas van Gaalen: a tunnel of dotted rings, each ring of 51 dots wider
 *        and further apart than the one inside it, their centres strung along u_3d's sine
 *        tables, so the tunnel bends as the tables are walked.
 *
 * The program draws as fast as the machine goes, with its wait for the retrace commented
 * out; here it draws a picture a retrace. Its colours run past the DAC's 6 bits, which keeps
 * their low 6, so the rings' bright greys wrap round to dark ones. Its sums are Pascal words,
 * so an index below 0 wraps round 65536 before its remainder by 255 is taken.
 */
class dot_wormhole final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(r, a) = (160 + c(x + 200 - r)/3 + r·cos a, 100 + s(y + 200 - r)/3 + r·sin a)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "WORMHOL1: rings of dots strung along a sine into a bending tunnel.";
    }

private:
    static constexpr int astep = 5;
    static constexpr int xst = 4;
    static constexpr int yst = 5;

    retrace_task run() override;
    // drawpolar: a dot at angle a of the ring of radius r about (xo, yo) from the middle
    void drawpolar(std::uint16_t xo, std::uint16_t yo, std::uint16_t r, std::uint16_t a, std::uint8_t c);

    std::array <std::uint8_t, screen_pixel_count> m_virscr{};
};

void dot_wormhole::drawpolar(std::uint16_t xo, std::uint16_t yo, std::uint16_t r, std::uint16_t a,
                             std::uint8_t c) {
    const auto x = static_cast <std::uint16_t>(bas_3d::ctab()[a] * r / bas_3d::divd + xo + 160);
    if (x > 319) {
        return;
    }
    const auto y = static_cast <std::uint16_t>(bas_3d::stab()[a] * r / bas_3d::divd + yo + 100);
    if (y > 199) {
        return;
    }
    m_virscr[static_cast <std::size_t>(y) * 320 + x] = c;
}

retrace_task dot_wormhole::run() {
    setvideo();
    for (int i = 1; i <= 255; ++i) {
        setrgb(static_cast <std::uint8_t>(i), 15 + (i >> 1), 15 + (i >> 1), 20 + (i >> 1));
    }
    cls(m_virscr);
    std::uint16_t x = 30;
    std::uint16_t y = 90;
    do {
        std::uint8_t c = 5;
        std::uint8_t lstep = 2;
        std::uint16_t j = 10;
        while (j < 220) {
            for (std::uint16_t i = 0; i < 255; i = static_cast <std::uint16_t>(i + astep)) {
                const auto back = static_cast <std::uint16_t>(200 - j);
                const int cx = bas_3d::ctab()[static_cast <std::uint16_t>(x + back) % 255] / 3;
                const int sy = bas_3d::stab()[static_cast <std::uint16_t>(y + back) % 255] / 3;
                drawpolar(static_cast <std::uint16_t>(cx), static_cast <std::uint16_t>(sy), j, i, c);
            }
            j = static_cast <std::uint16_t>(j + lstep);
            if (j % 5 == 0) {
                ++lstep;
                c = static_cast <std::uint8_t>(c + 10);
            }
        }
        x = static_cast <std::uint16_t>(xst + x % 255);
        y = static_cast <std::uint16_t>(yst + y % 255);
        flip(m_virscr, screen().pixels());
        cls(m_virscr);
        co_await vretrace();
    } while (!keypressed());
    clearkeybuf();
}

} // namespace

std::unique_ptr <effect_base> make_dot_wormhole() {
    return std::make_unique <dot_wormhole>();
}

} // namespace demoscene
