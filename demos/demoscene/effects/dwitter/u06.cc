#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u06 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet by katkip: three rings
 *        of 899 strokes round the middle, their radii wobbling in sines of the stroke and of the
 *        time.
 *
 * The loop's fourth ring, at j = 0, is drawn nowhere: 999 / 0 is infinite and its sine no number,
 * as in the dweet.
 */
class dweet_u06 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = (99 + cos(i + t)·(40 + 15j·sin(2i + 999/j)), "
               "50 + sin(2i + t - j)·(30 + 5j·sin(100/i - j) - i/99))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u06 (by katkip): three wobbling rings of strokes round the middle.";
    }

private:
    void dweet(float t) override {
        c.width = 200;
        for (j = 4; j-- != 0;) {
            for (i = 899; i-- != 0;) {
                fill_rect(99 + C(i + t) * (40 + S(i * 2 + 999 / j) * 15 * j),
                          50 * arf + S(i * 2 + t - j) * (30 + S(100 / i - j * 1) * 5 * j - i / 99), 1,
                          S(j + t + i / 2));
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u06() {
    return std::make_unique <dweet_u06>();
}

} // namespace demoscene
