#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u24 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/7275 by
 *        lionleaf, a remix of d/7272: a cylinder of 700 dots turning in perspective, the nearer
 *        larger.
 *
 * (sin 99i, cos 99i) puts dot i on a circle and cos 55i along its axis, the large multiples
 * scattering the 700 dots over a cylinder without a random number; cos t and sin t turn it about
 * the upright axis, and b = (4 - z·cos t + X·sin t)/700 divides both place and side.
 */
class dot_cylinder final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(X, z) = (sin 99i, cos 55i), b = (4 - z·cos t + X·sin t)/700, at 700 + (X·cos t + z·sin t)/b";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u24 (d/7275 by lionleaf): a cylinder of dots turning in perspective.";
    }

private:
    void dweet(float t) override {
        d = 700;
        i = 0;
        c.width += 0;
        while (i < d) {
            X = S(99 * i);
            z = C(55 * i);
            b = (4 - z * C(t) + X * S(t)) / d;
            fill_rect(d + (X * C(t) + z * S(t)) / b, d + C(99 * i++) / b, .03 / b, .03 / b);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dot_cylinder() {
    return std::make_unique <dot_cylinder>();
}

} // namespace demoscene
