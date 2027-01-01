#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u02 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/9427 by katkip,
 *        a remix of d/9426: a grid of 50-pixel cells, each the colour l² + r² + 350·cos(2t·l·r/625)
 *        of its row l and the column r before it, its rings turning as the time goes on.
 *
 * One while loop walks the grid by hand in two globals, ++r across and l down, r going back to -1
 * after column 39, and the colour's low byte wraps l² + r² into rings round the top left cell, the
 * cosine term turning them. The dweet's colour is a hue; the sample makes it a grey, its low byte.
 */
class corner_rings final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "colour(l, r) = l² + r² + 350·cos(2t·l·r/625), its low byte";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u02 (d/9427 by katkip): a grid of cells whose "
               "colours ring round the corner as the time goes on.";
    }

private:
    void dweet(float t) override {
        if (t == 0) {
            l = 0;
            r = -1;
        }
        while (l < 22 * arf) {
            fill_style = to_u8(l * l + C(t * 2 * l / 25 * r / 25) * 350 + r * r);
            fill_rect(++r * 50, l * 50, 50, 50);
            if (r > 38) {
                l++;
                r = -1;
            }
        }
        l = 0;
    }
};

} // namespace

std::unique_ptr <effect_base> make_corner_rings() {
    return std::make_unique <corner_rings>();
}

} // namespace demoscene
