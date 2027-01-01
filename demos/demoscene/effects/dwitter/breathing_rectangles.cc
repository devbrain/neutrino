#include "dwitters.hh"
#include "dwitter_program.hh"

#include <euler/math/basic.hh>

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief uu16 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a 10x10 grid of rectangles, each growing and shrinking at its own speeds:
 *        60·cos((a + b + 1)t) by 60·sin((a - b)t).
 *
 * One counter walks the 10 by 10 grid, a = i mod 10 and b = floor(i/10), and each rectangle's sides
 * are a cosine and a sine of t at the speeds a + b + 1 and a - b, drawn back from the corner where
 * negative.
 */
class breathing_rectangles final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "size(a, b) = 60·(cos((a + b + 1)t), sin((a - b)t))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter uu16 (author not named): a grid of rectangles growing and shrinking at their own speeds.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        for (i = 0; i < 100; i++) {
            a = M(i, 10);
            b = euler::floor(static_cast <double>(i / 10));
            fill_rect(600 + a * 80, 140 + b * 80, 60 * C((a + b + 1) * t), 60 * S((a - b) * t));
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_breathing_rectangles() {
    return std::make_unique <breathing_rectangles>();
}

} // namespace demoscene
