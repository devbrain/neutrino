#include "stretchers.hh"
#include "../../bas_logo.hh"
#include "../../bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT2 by Bas van Gaalen ("Bitmap effect, no2"): the 102x32 logo melting down the
 *        screen. A pass picks one of 22 strips five pixels wide at random and, until it reaches
 *        row 149, lifts its top five rows; every strip's rows from its top down then move down
 *        by one, so the logo drips off the bottom, strip by strip.
 *
 * The program drew its passes as fast as it ran; here a pass takes a retrace. It moved row 199
 * into the memory past the screen, which nothing read; that copy is left out. Fifty passes after
 * the last strip reaches the top, the program ended; it starts again.
 */
class logo_melt final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "strip s = random(22): top(s) -= 5 while top(s) > 149; every strip's rows top..198 move down 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT2: the 102x32 logo melting down the screen in 22 strips, one at random lifted a pass.";
    }

private:
    static constexpr int strips = 22;
    static constexpr int left = 110;               // the first strip's column
    static constexpr int strip_width = 5;

    retrace_task run() override;
};

retrace_task logo_melt::run() {
    setvideo();
    // InstallColors
    const auto& palette = bas_logo::palette();
    for (std::size_t i = 0; i < 256; ++i) {
        setrgb(static_cast <std::uint8_t>(i), palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]);
    }
    // PutPicture: the logo's columns from 1, as the program reads them
    const std::span <std::uint8_t> pixels = screen().pixels();
    randomize();
    const auto& picture = bas_logo::pixels();
    for (int x = 1; x <= bas_logo::width; ++x) {
        for (int y = 0; y < bas_logo::height; ++y) {
            pixels[static_cast <std::size_t>((y + 150) * screen_width + x + left)] =
                picture[static_cast <std::size_t>(y * bas_logo::width + x)];
        }
    }
    co_await delay(1000);
    std::array <int, strips> top{};
    top.fill(199);
    bool escape = false;
    int after = 0;
    do {
        co_await vretrace();
        const int s = random(strips);
        if (top[static_cast <std::size_t>(s)] > 149) {
            top[static_cast <std::size_t>(s)] -= 5;
        }
        for (int x = left + s * strip_width; x < left + (s + 1) * strip_width; ++x) {
            pixels[static_cast <std::size_t>(top[static_cast <std::size_t>(s)] * screen_width + x)] = 0;
        }
        for (int i = 0; i < strips; ++i) {
            for (int y = screen_height - 2; y >= top[static_cast <std::size_t>(i)]; --y) {
                for (int x = left + i * strip_width; x < left + (i + 1) * strip_width; ++x) {
                    pixels[static_cast <std::size_t>((y + 1) * screen_width + x)] =
                        pixels[static_cast <std::size_t>(y * screen_width + x)];
                }
            }
        }
        if (!escape) {
            int sum = 0;
            for (const int t : top) {
                sum += t;
            }
            escape = sum == strips * 149;
        } else {
            ++after;
        }
    } while (after != 50);
}

} // namespace

std::unique_ptr <effect_base> make_logo_melt() {
    return std::make_unique <logo_melt>();
}

} // namespace demoscene
