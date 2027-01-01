#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u19 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a cube of 512 dots, 8 a side, turning, each dot sized by its depth.
 *
 * One counter l gives a dot's three coordinates by its bits, i = l >> 6, j = l >> 3 & 7 and
 * k = l mod 8 - 4, cos t and sin t turn them, and z = 20 + i·sin t - j·cos t scales both a dot's
 * place and its size.
 */
class dweet_u19 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(i, j, k) = (l >> 6, l >> 3 & 7, l mod 8 - 4), z = 20 + i·sin t - j·cos t";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u19 (author not named): a cube of dots turning, each sized by its depth.";
    }

private:
    void dweet(float t) override {
        for (l = static_cast <float>(c.width = 512), a = C(t), b = S(t); l-- != 0;
             d = .2 * z / a,
             fill_rect((k - a * a * i - b * a * j + b / a) * z + 300, (a * i + b * j + a * k) * z + 99, d, d)) {
            i = static_cast <float>(to_int(l) >> 6), j = static_cast <float>((to_int(l) >> 3) & 7),
            k = static_cast <float>(to_int(l) % 8 - 4), z = 20 + b * i - a * j;
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u19() {
    return std::make_unique <dweet_u19>();
}

} // namespace demoscene
