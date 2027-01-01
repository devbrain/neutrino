#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u04 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet by smtsjhr: a 40x40
 *        grid of rectangles, each turning at its own speed: its sides the sine and the cosine of
 *        (j·k + 1600)·t/1000.
 *
 * One counter walks the 40 by 40 grid, k = i mod 40 and j = (i - k)/40, and sides of 50·sin f by
 * 50·cos f, drawn back from the corner where negative, fake a turn at a speed j·k + 1600 of each
 * cell's own.
 */
class turning_rectangles final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "f = (j·k + 1600)·t/1000, size = 50·(sin f, cos f)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u04 (by smtsjhr): a grid of rectangles, each turning at its own speed.";
    }

private:
    void dweet(float t) override {
        c.width = 1920;
        n = 40;
        d = 50;
        for (i = 0; i < n * n; i++) {
            k = M(i, n);
            j = (i - k) / n;
            f = (j * k + n * n) * t / 1000;
            fill_rect(d * j, d * k, d * S(f), d * C(f));
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_turning_rectangles() {
    return std::make_unique <turning_rectangles>();
}

} // namespace demoscene
