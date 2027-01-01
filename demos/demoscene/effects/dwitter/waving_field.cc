#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u00 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: rows of squares in perspective, the nearer larger, each lifted by cosines of
 *        its column and of the time, so the field waves towards the viewer.
 *
 * One counter walks rows and columns: k counts down from 1999, k >> 6 is the row j, whose 0 ends
 * the loop, k mod 64 the column i, and g = 960/(35 - j) the perspective scale, g²/200 the square's
 * side.
 */
class waving_field final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "g = 960/(35 - j), (x, y) = g·(i - j + 4, 8 + 3·cos(i/4)·cos((30t - j)/4)), size g²/200";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u00 (author not named): a field of squares in perspective, waving towards the viewer.";
    }

private:
    void dweet(float t) override {
        for (k = 2e3; (j = static_cast <float>(to_int(--k) >> 6)) != 0;
             s = g * g / 200, fill_rect((i - j + 4) * g, (8 + C(i / 4) * C((t * 30 - N(j)) / 4) * 3) * g, s, s)) {
            i = M(k, 64), g = 960 / (35 - j);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_waving_field() {
    return std::make_unique <waving_field>();
}

} // namespace demoscene
