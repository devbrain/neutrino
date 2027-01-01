#include "picture_scale.hh"
#include "../../pictures/explorer_logo_small.hh"
#include "../../runtime/pascal_program.hh"
#include "../../runtime/turbo_pascal_real.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Scaling by a step per pixel: the logo drawn into a 2n x n corner, each screen pixel
 *        reading the logo at its coordinates times the logo's size over the rectangle's.
 *
 * The steps 102 / 2n and 31 / n are worked out once; screen pixel (x, y) takes the logo's pixel
 * at (round(x·102 / 2n), round(y·31 / n)). n runs from 1 to 100, one size a retrace, each drawn
 * over the last; then the program waits for a key (Enter) and ends.
 *
 * Port notes: EFFECT5 by Bas van Gaalen ("Bitmap effect, no5, Scaling (SLOW!)"). Built for the
 * 80x87 ({$N+}), it rounds a pixel that lands on a half to the even neighbour.
 */
class logo_scaling final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "screen(x, y) = logo(round(x·102 / 2n), round(y·31 / n)), n = 1..100";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT5: the 102x32 logo scaled up from 2x1 to 200x100 pixels, a size a retrace.";
    }

private:
    retrace_task run() override;
    void scale(std::uint16_t width, std::uint16_t height, std::uint16_t logo_width, std::uint16_t logo_height);
};

void logo_scaling::scale(std::uint16_t width, std::uint16_t height, std::uint16_t logo_width,
                         std::uint16_t logo_height) {
    namespace tp = turbo_pascal;
    const tp::real step_x = tp::fpu_quotient(logo_width, width);
    const tp::real step_y = tp::fpu_quotient(logo_height, height);
    const auto& logo = explorer_logo_small::pixels();
    const auto pixels = screen().pixels();
    for (std::uint16_t x = 0; x < width; ++x) {
        const std::int64_t column = tp::fpu_rounded_product(x, step_x);
        for (std::uint16_t y = 0; y < height; ++y) {
            const std::int64_t from = tp::fpu_rounded_product(y, step_y) * logo_width + column;
            pixels[static_cast <std::size_t>(y) * screen_width + x] = logo.at(static_cast <std::size_t>(from));
        }
    }
}

retrace_task logo_scaling::run() {
    set_mode_13h();
    set_palette(explorer_logo_small::palette());
    for (std::uint16_t x = 1; x <= 100; ++x) {
        scale(static_cast <std::uint16_t>(2 * x), x, explorer_logo_small::width, 31);
        co_await wait_retrace();
    }
    while (!key_pressed()) {
        co_await wait_retrace();
    }
}

} // namespace

std::unique_ptr <effect_base> make_logo_scaling() {
    return std::make_unique <logo_scaling>();
}

} // namespace demoscene
