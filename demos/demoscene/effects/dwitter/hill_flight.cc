#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u25 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/1978 by
 *        recursive, a remix of d/1976: a flight over hills: 255 rows of bars in perspective, their
 *        heights cosines moving towards the viewer, the higher lighter.
 *
 * d, the row's distance, runs from 255 in to 1 so the nearer rows are drawn over the farther, and
 * dividing by it is the whole perspective, 8000X/d across and 70000/d down; a = d/9 + 6t moves the
 * cosine hills towards the viewer, and cos(X xor d) adds a cheap noise to the grey. The dweet's
 * colours are its heights; the sample makes them greys.
 */
class hill_flight final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "h = 35·(cos a + cos(X/9 + a/3)), a = d/9 + 6t, at (960 + 8000X/d, 100 + 70000/d - h)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u25 (d/1978 by recursive): a flight over hills of cosines, row after row in perspective.";
    }

private:
    void dweet(float t) override {
        for (d = 256; --d != 0;) {
            for (X = -32; ++X < 32; fill_rect(960 + X * 8e3 / d, 100 + 7e4 / d - h, 120, 9)) {
                a = d / 9 + t * 6, h = (C(a) + C(X / 9 + a / 3)) * 35, g = h + C(to_int(X) ^ to_int(d)) * 6 + 90,
                fill_style = R(g / .8);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_hill_flight() {
    return std::make_unique <hill_flight>();
}

} // namespace demoscene
