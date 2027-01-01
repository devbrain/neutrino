#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u07 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a 48x30 grid of squares but the last, each's size a sine of its distance from
 *        the middle, pulsing out in rings.
 *
 * The whole dweet is a for header with an empty body: i counts down the grid, X = i mod 48 its
 * column and Y = trunc(i/48) its row, and in the side fmod(200·sin(t·cos d)·d², 45) cos d changes
 * with the distance from the middle, so the sines drift apart into rings as t grows. In floats
 * 1296 · arf comes to just under 1440, so the grid's last square is not drawn.
 */
class pulsing_squares final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "d = 1 - ((x - 24)² + (y - 13)²)/300, size = fmod(200·sin(t·cos d)·d², 45)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u07 (author not named): a grid of squares pulsing out from the middle in rings.";
    }

private:
    void dweet(float t) override {
        c.width ^= 0;
        for (i = static_cast <float>(to_int(1296 * arf)); i-- != 0;
             X = M(i, 48), Y = N(i / 48), d = 1 - ((X - 24) * (X - 24) + (Y - 13) * (Y - 13)) / 300,
             s = M(200 * S(t * C(d)) * d * d, 45), fill_rect(X * 40 - s / 2, Y * 40 - s / 2, s, s)) {
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_pulsing_squares() {
    return std::make_unique <pulsing_squares>();
}

} // namespace demoscene
