#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u12 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a sphere of 8000 dots wound from pole to pole, turning, each dot's size a
 *        remainder of sines.
 *
 * One loop over the latitude j, from 2 down to -2 in 8000 steps, winds the dots from pole to pole,
 * the longitude l = 500j - t going on a quarter radian a dot, and each dot's side is a remainder of
 * sines of a second counter i, times cos(l/2).
 */
class pole_wound_sphere final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = 500·(cos j·sin(500j - t), sin j), size = fmod(20, 35·sin i·cos(0.1 + i/1000))·cos(l/2)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u12 (author not named): a sphere of dots wound from pole to pole, turning.";
    }

private:
    void dweet(float t) override {
        r = 500;
        c.width ^= 0;
        for (i = j = 2; j > -2; j -= 1 / 2e3) {
            l = j * r - t, D = (M(20, (S(i) * 50) * C(.1 + i / 1000) * .7)) * C(l / 2), i += .25032,
            fill_rect(C(j) * S(l) * r + 999, S(j) * r + 520, D, D);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_pole_wound_sphere() {
    return std::make_unique <pole_wound_sphere>();
}

} // namespace demoscene
