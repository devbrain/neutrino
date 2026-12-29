#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u13 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: two metaballs, one still and one sliding across and round again every 12
 *        seconds, their sum of inverse squares above 1 filled in 12-pixel squares.
 */
class dweet_u13 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "1/r1² + 1/r2² > 1, ball 2 at x = (t mod 12) - 6";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u13 (author not named): two metaballs, one sliding through the other.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        for (i = -2; i < 2; i += .05) {
            for (j = -4; j < 4; j += .05) {
                if (1 / (j * j + i * i) + 1 / ((j - M(t, 12) + 6) * (j - to_int(t) % 12 + 6) + i * i) > 1) {
                    fill_rect(j * 240 + 960, i * 240 + 540, 12, 12);
                }
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u13() {
    return std::make_unique <dweet_u13>();
}

} // namespace demoscene
