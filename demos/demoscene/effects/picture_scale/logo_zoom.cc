#include "picture_scale.hh"
#include "../../pictures/explorer_logo_small.hh"
#include "../../runtime/pascal_program.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A zoom by whole pixel sizes: each of the logo's pixels drawn as an n x n block, n one
 *        larger each retrace.
 *
 * The 102x32 logo's pixel (x, y) fills screen pixels (x·n + i, y·n + j) for i and j from 1 to n,
 * so it lies a pixel down and right of the corner; n runs from 1 to 19, each size drawn over the
 * last and clipped to the screen. After a second on the largest the program ends.
 *
 * Port notes: EFFECT3 by Bas van Gaalen ("Bitmap effect, no3, Zoom (SLOW!)"). Enter, a key,
 * ends the zoom early.
 */
class logo_zoom final : public pascal_program {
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
    set_mode_13h();
    set_palette(explorer_logo_small::palette());
    const auto& picture = explorer_logo_small::pixels();
    int size_x = 1;
    int size_y = 1;
    do {
        co_await wait_retrace();
        for (int x = 0; x < explorer_logo_small::width; ++x) {
            for (int y = 0; y < explorer_logo_small::height; ++y) {
                const std::uint8_t c = picture[static_cast <std::size_t>(y * explorer_logo_small::width + x)];
                for (int i = 1; i <= size_x; ++i) {
                    for (int j = 1; j <= size_y; ++j) {
                        screen().draw_point(x * size_x + i, y * size_y + j, c);
                    }
                }
            }
        }
        ++size_x;
        ++size_y;
    } while (!key_pressed() && size_x != 20);
    co_await delay(1000);
}

} // namespace

std::unique_ptr <effect_base> make_logo_zoom() {
    return std::make_unique <logo_zoom>();
}

} // namespace demoscene
