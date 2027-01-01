#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u01 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/15798 by
 *        smtsjhr: a grid of 20-pixel cells, each's grey a sine of the product of its distances from
 *        the middle, its frequency growing with the time into a moiré of hyperbolas.
 *
 * The whole picture is one sine of the product (x - 960)·(y - 540), which is constant along
 * hyperbolas round the middle, and as 0.0002·t multiplies it the fringes crowd in. The dweet shades
 * black cells' alpha; the sample makes the sine a grey.
 */
class hyperbola_moire final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "grey = 255·(1/2 + 1/2·sin(0.0002·t·(x - 960)·(y - 540)))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u01 (d/15798 by smtsjhr): a moiré of hyperbolas, "
               "a sine of the product of the distances from the middle.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        for (i = 0; i < 2000; i += 20) {
            for (j = 0; j < 1200 * arf; j += 20) {
                fill_style = R(255 * (.5 + .5 * S(.0002 * t * (i - 960) * (j - 540))));
                fill_rect(i, j, 20, 20);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_hyperbola_moire() {
    return std::make_unique <hyperbola_moire>();
}

} // namespace demoscene
