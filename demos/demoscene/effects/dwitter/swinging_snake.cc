#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u08 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a chain of 200 squares down the screen, swinging as a snake in cosines of the
 *        time.
 *
 * Square i is 8 below the one before and across at 400·cos(i + 2t), a radian further round the
 * cosine, so the chain zigzags and the zigzag travels as t grows, and cos 5t swings the whole chain
 * across and down.
 */
class swinging_snake final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = (900 + 200·cos 5t + 400·cos(i + 2t), 8i - 100 + 100·cos 5t)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u08 (author not named): a chain of squares swinging as a snake.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        for (i = 0; i < 200; i++) {
            y = i * 8 - 100;
            a = 900 + C(t * 5) * 200 + C(i + t * 2) * 400;
            fill_rect(a, y + C(t * 5) * 100, 20, 20);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_swinging_snake() {
    return std::make_unique <swinging_snake>();
}

} // namespace demoscene
