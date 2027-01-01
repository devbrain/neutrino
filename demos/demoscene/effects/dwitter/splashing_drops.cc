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
 *
 * Each drop's phase a = (t + cos i) mod 2 does everything: int(a) is 0 while the drop falls and 1
 * once it has landed, so its dots sit together on the falling drop and then spread into a ring of
 * radius (a - 1)·400, a quarter as tall as it is wide, while cos(i·i) scatters the drops across.
 */
class splashing_drops final : public dwitter_program {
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

std::unique_ptr <effect_base> make_splashing_drops() {
    return std::make_unique <splashing_drops>();
}

} // namespace demoscene
