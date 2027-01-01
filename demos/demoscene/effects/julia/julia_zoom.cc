#include "julias.hh"
#include "../../runtime/pascal_program.hh"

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
 * @brief A precomputed zoom: the Julia set of c = 0.3 - 0.5i drawn six times at widening windows
 *        of the plane, then the pictures played back and forth, a picture a retrace.
 *
 * Picture k, k = -3 to 2, covers -2 - k/2 to 2 + k/2 on both axes. A pixel's z is iterated
 * z → z² + c; its colour is the step at which z leaves the disc of radius 2 or the square
 * |x|, |y| ≤ 2, and 0 when it stays 64 steps. The palette's 64 entries rise from a dark grey-blue
 * to light blue. Once the six pictures are stored, each retrace copies the next to the screen,
 * the order turning back at the first and the last, so the set zooms in and out.
 *
 * Port notes: FRACZOOM by Bas van Gaalen. Here the pictures are drawn a column a retrace, so the
 * six take 27 seconds; its sums are long doubles and its stored values doubles, as on the 80x87.
 * Enter ends the playback, and the program starts again.
 */
class julia_zoom final : public pascal_program {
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
    constexpr double c_real = 0.3;
    constexpr double c_imaginary = -0.5;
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
                auto z_real = static_cast <double>(-2 - 0.5L * zoom + column / step_x);
                auto z_imaginary = static_cast <double>(2 + 0.5L * zoom - row / step_y);
                int i = 0;
                bool out = false;
                do {
                    const auto next_x =
                        static_cast <double>(static_cast <long double>(z_real) * z_real -
                                             static_cast <long double>(z_imaginary) * z_imaginary + c_real);
                    const auto next_y =
                        static_cast <double>(2 * static_cast <long double>(z_real) * z_imaginary + c_imaginary);
                    z_real = next_x;
                    z_imaginary = next_y;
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
    // The pictures back and forth
    int n = 0;
    int direction = 1;
    do {
        co_await wait_retrace();
        std::ranges::copy(frames[static_cast <std::size_t>(n)], pixels.begin());
        n += direction;
        if (n == pictures - 1 || n == 0) {
            direction = -direction;
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_julia_zoom() {
    return std::make_unique <julia_zoom>();
}

} // namespace demoscene
