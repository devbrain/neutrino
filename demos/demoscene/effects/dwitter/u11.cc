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
 */
class dweet_u11 final : public dwitter_program {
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

std::unique_ptr <effect_base> make_dweet_u11() {
    return std::make_unique <dweet_u11>();
}

} // namespace demoscene
