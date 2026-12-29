#include "picture_scale.hh"
#include "../../bas_logo.hh"
#include "../../bas_program.hh"
#include "../../turbo_pascal_real.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT5 by Bas van Gaalen ("Bitmap effect, no5, Scaling (SLOW!)"): the 102x32 logo
 *        scaled into the corner at 2x by x pixels for x = 1 to 100, one size a retrace, each
 *        over the last; then it waits for a key (Enter), and the program ends.
 *
 * Built for the 80x87 ({$N+}), it rounds where a pixel lands on a half to the even neighbour.
 */
class logo_scaling final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "screen(x, y) = logo(round(x·102 / 2n), round(y·31 / n)), n = 1..100";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT5: the 102x32 logo scaled up from 2x1 to 200x100 pixels, a size a retrace.";
    }

private:
    retrace_task run() override;
    void scale(std::uint16_t scx, std::uint16_t scy, std::uint16_t maxx, std::uint16_t maxy);
};

void logo_scaling::scale(std::uint16_t scx, std::uint16_t scy, std::uint16_t maxx, std::uint16_t maxy) {
    namespace tp = turbo_pascal;
    const tp::real stx = tp::fpu_quotient(maxx, scx);
    const tp::real sty = tp::fpu_quotient(maxy, scy);
    const auto& pic = bas_logo::pixels();
    const auto pixels = screen().pixels();
    for (std::uint16_t x = 0; x < scx; ++x) {
        const std::int64_t column = tp::fpu_rounded_product(x, stx);
        for (std::uint16_t y = 0; y < scy; ++y) {
            const std::int64_t from = tp::fpu_rounded_product(y, sty) * maxx + column;
            pixels[static_cast <std::size_t>(y) * screen_width + x] = pic.at(static_cast <std::size_t>(from));
        }
    }
}

retrace_task logo_scaling::run() {
    setvideo();
    const auto& palette = bas_logo::palette();
    for (std::size_t i = 0; i < 256; ++i) {
        setrgb(static_cast <std::uint8_t>(i), palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]);
    }
    for (std::uint16_t x = 1; x <= 100; ++x) {
        scale(static_cast <std::uint16_t>(2 * x), x, bas_logo::width, 31);
        co_await vretrace();
    }
    while (!keypressed()) {
        co_await vretrace();
    }
}

} // namespace

std::unique_ptr <effect_base> make_logo_scaling() {
    return std::make_unique <logo_scaling>();
}

} // namespace demoscene
