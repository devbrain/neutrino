#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u03 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/1494 by
 *        Renaud___: 199 drops falling down the screen, each splashing into a ring of 50 dots as it
 *        lands, then falling again, every 2 seconds.
 */
class dweet_u03 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "a = (t + cos i) mod 2: falling to y = a·400·(cos²i + 2) below 1, a ring of radius (a - 1)·400 above";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u03 (d/1494 by Renaud___): drops falling and splashing into rings as they land.";
    }

private:
    void dweet(float t) override {
        i = 0;
        c.width += 0;
        l = c.width;
        h = 400;
        for (; ++i < 200;) {
            for (j = a = M(t + C(i), 2); j++ < 50;) {
                w = a * h - h;
                const int landed = to_int(a);
                fill_rect(l * C(i * i) + landed * w * C(j),
                          (landed != 0 ? h : a * h) * (C(i) * C(i) + 2) + w * S(j) / 4, 3, 3);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u03() {
    return std::make_unique <dweet_u03>();
}

} // namespace demoscene
