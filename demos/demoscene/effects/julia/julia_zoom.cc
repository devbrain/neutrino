#include "julias.hh"
#include "../../runtime/bas_program.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief FRACZOOM by Bas van Gaalen: the Julia set of c = 0.3 - 0.5i drawn six times, each at a
 *        wider window of the plane, then played back and forth as a zoom, a picture a retrace.
 *
 * The program drew each picture on the screen, column by column, as fast as the PC computed it;
 * here a column a retrace, so the six take 27 seconds, as long as they took a slow PC. Its reals
 * are doubles on the 80x87, which works in its 64-bit extended precision and keeps a double only
 * where the program stores one; here the sums are long doubles, which GCC and Clang on the x86
 * make the same 64-bit precision; MSVC's long double is a double, so there an orbit at the set's
 * edge can leave an iteration sooner or later.
 * A point's colour is the iteration its orbit left the radius-2 disc or square, 0 for one that
 * stays 64 iterations; the palette's entry 64 has a blue of 64, which the DAC's six bits take as
 * 0. Its third picture is all of FRACT3A, the same set at the same window, drawn once.
 */
class julia_zoom final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z ← z² + (0.3 - 0.5i), z₀ = x + iy on [-2 - k/2, 2 + k/2]², k = -3 .. 2, colour = escape step";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "FRACZOOM: six pictures of a Julia set at widening windows, played back and forth as a zoom.";
    }

private:
    static constexpr int pictures = 6;

    retrace_task run() override;
};

retrace_task julia_zoom::run() {
    constexpr double cx = 0.3;
    constexpr double cy = -0.5;
    constexpr int last_x = screen_width - 1;
    constexpr int last_y = screen_height - 1;
    set_mode_13h();
    for (int i = 1; i <= 64; ++i) {
        // Round, on the 80x87: the nearest, halves to even
        const long blue = std::lrint(static_cast <long double>(i) / 1.306122449L);
        screen().set_palette_color(i, dac_color(10 + i / 3, 10 + i / 3, 15 + static_cast <int>(blue)));
    }
    const std::span <std::uint8_t> pixels = screen().pixels();
    std::array <std::vector <std::uint8_t>, pictures> frames;
    for (int n = 0; n < pictures; ++n) {
        const int zoom = n - 3;
        for (int column = 0; column <= last_x; ++column) {
            for (int row = 0; row <= last_y; ++row) {
                const long double step_x = static_cast <long double>(last_x) / (4 + zoom);
                const long double step_y = static_cast <long double>(last_y) / (4 + zoom);
                auto zx = static_cast <double>(-2 - 0.5L * zoom + column / step_x);
                auto zy = static_cast <double>(2 + 0.5L * zoom - row / step_y);
                int i = 0;
                bool out = false;
                do {
                    const auto next_x = static_cast <double>(static_cast <long double>(zx) * zx -
                                                             static_cast <long double>(zy) * zy + cx);
                    const auto next_y = static_cast <double>(2 * static_cast <long double>(zx) * zy + cy);
                    zx = next_x;
                    zy = next_y;
                    ++i;
                    out = static_cast <long double>(next_x) * next_x +
                          static_cast <long double>(next_y) * next_y > 4 ||
                          std::abs(next_x) > 2 || std::abs(next_y) > 2;
                } while (i != 64 && !out);
                const int color = i != 64 ? i : 0;
                pixels[static_cast <std::size_t>(row * screen_width + column)] = static_cast <std::uint8_t>(color);
            }
            co_await wait_retrace();
        }
        frames[static_cast <std::size_t>(n)].assign(pixels.begin(), pixels.end());
    }
    // play ping pong
    int n = 0;
    int dir = 1;
    do {
        co_await wait_retrace();
        std::ranges::copy(frames[static_cast <std::size_t>(n)], pixels.begin());
        n += dir;
        if (n == pictures - 1 || n == 0) {
            dir = -dir;
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_julia_zoom() {
    return std::make_unique <julia_zoom>();
}

} // namespace demoscene
