#include "stretchers.hh"
#include "../../pictures/explorer_logo_small.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A logo melting down the screen in strips, a random strip lifted a pass.
 *
 * The 102x32 logo sits at rows 150 to 181, in 22 strips five pixels wide, each strip with a top
 * that starts at the screen's last row. After a second, each pass picks a strip at random, raises
 * its top five rows while the top is below row 149, and clears the strip's pixels on its top row;
 * then in every strip the rows from its top to the bottom move down by one. So the logo drips off
 * the bottom strip by strip as the tops rise into it. Fifty passes after every top has reached row
 * 149, the program ends.
 *
 * Port notes: EFFECT2 by Bas van Gaalen ("Bitmap effect, no2"). Its copy of row 199 into the
 * memory past the screen, which nothing read, is left out.
 */
class logo_melt final : public pascal_program {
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
    set_mode_13h();
    // InstallColors
    set_palette(explorer_logo_small::palette());
    // PutPicture: the logo's columns from 1, as the program reads them
    const std::span <std::uint8_t> pixels = screen().pixels();
    randomize();
    explorer_logo_small::put(pixels, left, 150);
    co_await delay(1000);
    std::array <int, strips> top{};
    top.fill(screen_height - 1);
    bool escape = false;
    int after = 0;
    do {
        co_await wait_retrace();
        const int strip = random(strips);
        if (top[static_cast <std::size_t>(strip)] > 149) {
            top[static_cast <std::size_t>(strip)] -= 5;
        }
        for (int x = left + strip * strip_width; x < left + (strip + 1) * strip_width; ++x) {
            pixels[static_cast <std::size_t>(top[static_cast <std::size_t>(strip)] * screen_width + x)] = 0;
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
