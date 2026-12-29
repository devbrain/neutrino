#include "picture_scale.hh"
#include "../../bas_logo.hh"
#include "../../bas_program.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT3 by Bas van Gaalen ("Bitmap effect, no3, Zoom (SLOW!)"): the 102x32 logo
 *        drawn a pixel down and right of the corner at one, two, ... 19 screen pixels a pixel,
 *        one size a retrace, each over the last and clipped to the screen; a second on the
 *        largest, and the program ends.
 */
class logo_zoom final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "screen(x·n + i, y·n + j) = logo(x, y), i, j = 1..n, n = 1..19";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT3: the 102x32 logo blown up a pixel size a retrace, from 1 to 19 screen pixels.";
    }

private:
    retrace_task run() override;
};

retrace_task logo_zoom::run() {
    setvideo();
    const auto& palette = bas_logo::palette();
    for (std::size_t i = 0; i < 256; ++i) {
        setrgb(static_cast <std::uint8_t>(i), palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]);
    }
    const auto& picture = bas_logo::pixels();
    const auto pixels = screen().pixels();
    int xend = 1;
    int yend = 1;
    do {
        co_await vretrace();
        for (int x = 0; x < bas_logo::width; ++x) {
            for (int y = 0; y < bas_logo::height; ++y) {
                const std::uint8_t c = picture[static_cast <std::size_t>(y * bas_logo::width + x)];
                for (int i = 1; i <= xend; ++i) {
                    for (int j = 1; j <= yend; ++j) {
                        if (x * xend + i < screen_width && y * yend + j < screen_height) {
                            pixels[static_cast <std::size_t>((y * yend + j) * screen_width + x * xend + i)] = c;
                        }
                    }
                }
            }
        }
        ++xend;
        ++yend;
    } while (!keypressed() && xend != 20);
    co_await delay(1000);
}

} // namespace

std::unique_ptr <effect_base> make_logo_zoom() {
    return std::make_unique <logo_zoom>();
}

} // namespace demoscene
