#include "lissajous.hh"
#include "../../bas_program.hh"
#include "../../turbo_pascal_real.hh"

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
 * @brief PLOT by Bas van Gaalen: a screen-saver kind of plot routine. A chain of 76 dots on
 *        the sums of two sines across and two down, drawn ten times a retrace, each time further
 *        along the sines and brighter, so a bright head runs ahead of nine dimmer shades.
 *
 * Each of the ten passes first clears where the chain's dots are now, then draws its shade, so
 * the dots nearest the start are cleared and those of the dimmer shades stay until a later
 * clear lands on them. The program seeds the random numbers and never asks for one. Its sines
 * are Reals of Turbo Pascal's software arithmetic, which at π/6 and the like come to a half or a
 * hair over, so 49 of them round away from 0, to 25, where a double's sine a hair under a half
 * gives 24; the double's sine rounded to a Real's 40 bits is the half.
 */
class dot_chain final : public bas_program {
public:
    dot_chain();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(i) = (s₁(x₁ + 2i) + s₂(x₂ + 3i) + 60, s₁(y₁ + 3i) + s₂(y₂ + 2i)), shade j 5j steps on";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLOT: a chain of dots on four sines, ten shades of it a retrace, brightest ahead.";
    }

private:
    static constexpr int f = 5;
    static constexpr int dots = 75;
    static constexpr int sinlen1 = 600;
    static constexpr int sinlen2 = 300;
    static constexpr int xstep1 = 2;
    static constexpr int xstep2 = 3;
    static constexpr int ystep1 = 3;
    static constexpr int ystep2 = 2;
    static constexpr int xspeed1 = 3;
    static constexpr int xspeed2 = 2;
    static constexpr int yspeed1 = 2;
    static constexpr int yspeed2 = 3;

    retrace_task run() override;

    std::array <std::uint8_t, sinlen1 + 1> m_sintab1{};
    std::array <std::uint8_t, sinlen2 + 1> m_sintab2{};
};

dot_chain::dot_chain() {
    // Reals of the software arithmetic: a sine of a half times 49 is 24.5, which rounds to 25
    using turbo_pascal::software_real;
    for (int i = 0; i <= sinlen1; ++i) {
        const double v = software_real(software_real(std::sin(i * (4 * std::numbers::pi) / sinlen1)) * 49);
        m_sintab1[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(std::lround(v) + 50);
    }
    for (int i = 0; i <= sinlen2; ++i) {
        const double v = software_real(software_real(std::sin(i * (4 * std::numbers::pi) / sinlen2)) * 39);
        m_sintab2[static_cast <std::size_t>(i)] = static_cast <std::uint8_t>(std::lround(v) + 50);
    }
}

retrace_task dot_chain::run() {
    setvideo();
    for (int i = 0; i <= 63; ++i) {
        setrgb(static_cast <std::uint8_t>(i), i / 3, i / 2, i / 2);
    }
    randomize();
    int xst1 = 50;
    int xst2 = 130;
    int yst1 = 0;
    int yst2 = 70;
    const auto s1 = [this](int i) { return static_cast <int>(m_sintab1[static_cast <std::size_t>(i % sinlen1)]); };
    const auto s2 = [this](int i) { return static_cast <int>(m_sintab2[static_cast <std::size_t>(i % sinlen2)]); };
    const auto pixels = screen().pixels();
    do {
        co_await vretrace();
        for (int j = 0; j <= 9; ++j) {
            for (int i = 0; i <= dots; ++i) {
                const int off = (s1(yst1 + i * ystep1) + s2(yst2 + i * ystep2)) * 320 + s1(xst1 + i * xstep1) +
                                s2(xst2 + i * xstep2) + 60;
                const int on =
                    (s1(yst1 + yspeed1 * f * j + i * ystep1) + s2(yst2 + yspeed2 * f * j + i * ystep2)) * 320 +
                    s1(xst1 + xspeed1 * f * j + i * xstep1) + s2(xst2 + xspeed2 * f * j + i * xstep2) + 60;
                pixels[static_cast <std::size_t>(off)] = 0;
                pixels[static_cast <std::size_t>(on)] = static_cast <std::uint8_t>(18 + 5 * j);
            }
        }
        xst1 = (xst1 + xspeed1) % sinlen1;
        xst2 = (xst2 + xspeed2) % sinlen2;
        yst1 = (yst1 + yspeed1) % sinlen1;
        yst2 = (yst2 + yspeed2) % sinlen2;
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_dot_chain() {
    return std::make_unique <dot_chain>();
}

} // namespace demoscene
