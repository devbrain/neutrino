#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u11 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: 540 squares on a spiral seen edge on in perspective, turning, the nearer
 *        larger.
 *
 * The whole dweet is a for header: square i is at radius i and angle a = i - t of a spiral,
 * l = i·sin a across, which sin t and cos t turn about the upright axis into a place across and a
 * depth z = 540 - l·cos t, and 540/z is the perspective, 4860/z the side.
 */
class turning_spiral final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "l = i·sin(i - t), z = 540 - l·cos t, size = 4860/z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u11 (author not named): squares on a spiral seen in perspective, turning.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        g = 540;
        for (i = 0; i < g; a = i - t, l = S(a) * i, z = g - l * C(t), s = g * 9 / z,
             fill_rect(960 + 18 / (z * 18) * l * S(t) * g, g + C(a) * i / z * g, s, s), ++i) {
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_turning_spiral() {
    return std::make_unique <turning_spiral>();
}

} // namespace demoscene
