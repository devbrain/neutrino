#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u21 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a 30x30 grid of dots seen at an angle, rippling out from its middle.
 */
class dweet_u21 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z = 16·sin(0.02·((15 - a)² + (15 - y)²) + 5t)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u21 (author not named): a grid of dots seen at an angle, rippling out from its middle.";
    }

private:
    void dweet(float t) override {
        c.width = 640;
        for (i = 0; i < 900; i++) {
            a = M(i, 30);
            y = i / 30;
            fill_rect(a * 10 + y * 10,
                      180 - a * 5 + y * 5 - S(((15 - a) * (15 - a) + (15 - y) * (15 - y)) * 0.02 + t * 5) * 16, 2, 2);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u21() {
    return std::make_unique <dweet_u21>();
}

} // namespace demoscene
