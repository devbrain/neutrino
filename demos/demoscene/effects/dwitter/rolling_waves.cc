#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u22 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/2556 by
 *        cantelope, a remix of d/2554: waves rolling towards the viewer: 99x58 squares in
 *        perspective, their height a product of sines.
 *
 * j is the depth and dividing by it is the whole perspective, 960·(X, Y)/j for the place and 99/j
 * the side, and the height 2 + sin(i/5)·sin(j/5 + 3t) moves its crests to smaller j, towards the
 * viewer. The dweet cuts the squares out of a white canvas; the sample draws them white on black.
 * The row at j = 0, its size 99 / 0, is drawn nowhere.
 */
class rolling_waves final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "Y = 2 + sin(i/5)·sin(j/5 + 3t), at (960 + 960X/j, 340 + 960Y/j), size 99/j";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u22 (d/2556 by cantelope): waves rolling towards the viewer in perspective.";
    }

private:
    void dweet(float t) override {
        w = 960, v = 340;
        for (i = 99; i-- != 0;) {
            for (j = 59; j-- != 0;) {
                X = i / 2 - 25 - C(t), Y = 2 + S(i / 5) * S(j / 5 + t * 3), s = 99 / j,
                fill_rect(w + 1 / j * X * w, v + Y / j * w, s, s);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_rolling_waves() {
    return std::make_unique <rolling_waves>();
}

} // namespace demoscene
