#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u26 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/11886 by
 *        katkip, a remix of d/11885: a grid of 30-pixel squares rippling, each column moved across
 *        by a sine of its row and the time, each row down by a cosine of its column.
 *
 * Two loops that count down in their tests walk the rows i and the columns j, and each square is
 * pushed 100·sin(i/4 + t) across and 100·cos(j/4 + t) down, so the grid sways with no state kept.
 */
class swaying_grid final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = 30·(j, i) + 100·(sin(i/4 + t), cos(j/4 + t)) - 100";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u26 (d/11886 by katkip): a grid of squares "
               "rippling, columns and rows swaying in sines of the time.";
    }

private:
    void dweet(float t) override {
        constexpr int seed = 4;
        for (i = static_cast <float>(to_int(43 * arf)); i-- != 0;) {
            for (j = 71; j-- != 0;) {
                fill_rect(j * 30 + S(i / seed + t) * 100 - 100, i * 30 + C(j / seed + t) * 100 - 100, 30, 30);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_swaying_grid() {
    return std::make_unique <swaying_grid>();
}

} // namespace demoscene
