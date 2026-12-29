#include "plasmas.hh"
#include "../../bas_program.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <span>

namespace demoscene {

namespace {

/**
 * @brief PLASMA3 by Bas van Gaalen: the table plasma in mode 13h, each cell a 4x2 block that
 *        checkers its colour c with c + 16 in 2x2 squares, 70 cells by 80 in the middle of the
 *        screen, under a palette of a teal ramp up and down, then a pink one.
 *
 * c + 16 is one 16-bit add over the cell's two bytes, so where c + 16 passes 255 the second
 * pixel of its pair is one more, as the program's add carried. The program ran until a key; one
 * that ends starts again here.
 */
class checker_plasma final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = stab[(stab[i + y] + x) mod 256] + stab[(stab[j] + y) mod 256], checkered with c + 16";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMA3: the table plasma in mode 13h, each cell checkered in two shades.";
    }

private:
    retrace_task run() override;
};

retrace_task checker_plasma::run() {
    setvideo();
    for (int x = 0; x <= 63; ++x) {
        setrgb(static_cast <std::uint8_t>(x), x / 4, x / 2, x / 2);
        setrgb(static_cast <std::uint8_t>(127 - x), x / 4, x / 2, x / 2);
        setrgb(static_cast <std::uint8_t>(127 + x), x, x / 4, x / 2);
        setrgb(static_cast <std::uint8_t>(254 - x), x, x / 4, x / 2);
    }
    std::array <std::uint8_t, 256> stab{};
    for (std::size_t x = 0; x < stab.size(); ++x) {
        // Pascal's Round, its 256 wrapping to 0 in the byte
        const double angle = 2 * std::numbers::pi * static_cast <double>(x) / 255;
        stab[x] = static_cast <std::uint8_t>(std::lround(std::sin(angle) * 128) + 128);
    }
    std::uint8_t i1 = 50;
    std::uint8_t j1 = 90;
    const std::span <std::uint8_t> pixels = screen().pixels();
    do {
        co_await vretrace();
        ++i1;
        ++j1;
        std::size_t di = 5 * 64 + 5 * 64 * 16 + 20;
        for (int si = 5; si < 85; ++si) {
            const std::uint8_t dl = stab[static_cast <std::uint8_t>(i1 + si)];
            const std::uint8_t dh = stab[j1];
            for (int cx = 10; cx < 80; ++cx) {
                const auto c = static_cast <std::uint8_t>(stab[static_cast <std::uint8_t>(dl + cx)] +
                                                          stab[static_cast <std::uint8_t>(dh + si)]);
                // ax = c:c, and ax + 0x1010 for the other shade, its carry into the high byte
                const auto ax = static_cast <std::uint16_t>(c << 8 | c);
                const auto bx = static_cast <std::uint16_t>(ax + 0x1010);
                const auto put = [&](std::size_t at, std::uint16_t v) {
                    pixels[at] = static_cast <std::uint8_t>(v);
                    pixels[at + 1] = static_cast <std::uint8_t>(v >> 8);
                };
                put(di, ax);
                put(di + 2, bx);
                put(di + 320, bx);
                put(di + 322, ax);
                di += 4;
            }
            di += 360;
        }
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_checker_plasma() {
    return std::make_unique <checker_plasma>();
}

} // namespace demoscene
