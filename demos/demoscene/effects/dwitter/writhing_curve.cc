#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u15 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a curve of 4000 dots, each step folded through sines and cosines of the one
 *        before and of the time, writhing.
 *
 * Each dot's a is worked out from the one before, through sin(2.4a - t), so the 4000 dots trace one
 * folded curve, while b = cos 1.56z is a plain cosine of the step z.
 */
class writhing_curve final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "a = sin(2.4a - t)·sin 2t + cos(a + b + t) + cos(2.34z + t), b = cos 1.56z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u15 (author not named): a curve of dots writhing in folded sines.";
    }

private:
    void dweet(float t) override {
        c.width = 999;
        for (a = b = z = 0, w = 140; z < 400; z += .1) {
            a = S(a * 2.4 - t) * S(t * 2) + C(a + b + t) + C(z * 2.34 + t), b = C(z * 1.56),
            fill_rect(a * w + 500, b * w + w + w, 2, 2);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_writhing_curve() {
    return std::make_unique <writhing_curve>();
}

} // namespace demoscene
