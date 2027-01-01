#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u23 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/193 by
 *        lionleaf, a remix of d/192: fireworks: a rocket rising and bursting into 210 sparks, a new
 *        one every 4 seconds.
 *
 * All 210 sparks share the rocket's path, y = 99 - 99d + 49d², a throw under gravity, until d
 * passes 1/2; then each moves out along the angle i at a speed 99·sin(99i), the sine of a large
 * multiple standing in for a random number, as sin(int(t/4) ^ 9) does for each firework's drift
 * across. The dweet's sparks are coloured; the sample shades each by its number.
 */
class dweet_u23 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "d = t mod 4: rising to 99 - 99d + 49d², then sparks out to 99·sin(99i)·(d - 1/2)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u23 (d/193 by lionleaf): fireworks: a rocket rising and bursting into sparks.";
    }

private:
    void dweet(float t) override {
        c.width = 199;
        f = 99;
        d = M(t, 4);
        for (i = 210; i-- != 0;) {
            r = d > .5 ? f * S(i * f) * (d - .5) : 0, fill_style = R(i),
            fill_rect(f + 29 * S(to_int(t / 4) ^ 9) * d + C(i) * r, f - d * f + d * d * 49 + S(i) * r, 1, 2);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u23() {
    return std::make_unique <dweet_u23>();
}

} // namespace demoscene
