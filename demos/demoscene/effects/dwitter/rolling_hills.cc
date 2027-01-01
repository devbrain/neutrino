#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u18 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/113 by
 *        icecuber: hills in perspective: 2691 columns of a 299-wide canvas, their heights sums of
 *        sines, the nearer larger and lighter, rolling past.
 *
 * One counter walks 9 rows of 299 columns, i mod 299 the column and i/299 the row, from the far row
 * to the near; each column is a bar from y·2000/i to the bottom, y a sum of sines of k, so the
 * nearer rows sit lower with taller hills and cover the farther, and 99t/row in k slides the nearer
 * rows faster. On the front row, the time over a row of 0 is infinite or no number, as in C: its
 * columns are drawn nowhere.
 */
class rolling_hills final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "k = 200000 + i + 99t/row, y = 49 + 5·cos(k/19) + sin k + 9·cos(k/23) + 7·sin(k/7), at 2000y/i";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u18 (d/113 by icecuber): hills rolling past in perspective, the nearer larger and lighter.";
    }

private:
    void dweet(float t) override {
        w = c.width = 299;
        for (i = 2691; i-- != 0;) {
            fill_style = R(2e5 / i), k = 2e5 + i + t / (0 | to_int(i / w)) * 99,
            y = 49 + C(k / 19) * 5 + S(k) + C(k / 23) * 9 + S(k / 7) * 7,
            fill_rect(static_cast <float>(to_int(i) % to_int(w)), y * 2e3 / i, 1, w);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_rolling_hills() {
    return std::make_unique <rolling_hills>();
}

} // namespace demoscene
