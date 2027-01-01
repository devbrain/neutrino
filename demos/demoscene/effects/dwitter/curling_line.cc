#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u20 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a line of 320 squares curling and uncurling, each turning from the one before
 *        by a sine of the time.
 *
 * A turtle walk: each square is 6 on from the one before in the heading
 * a = i/50 - 9·sin(t/4)·sin(i/10), so one sine of the time bends every heading at once and the line
 * curls and uncurls.
 */
class curling_line final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "heading a = i/50 - 9·sin(t/4)·sin(i/10), each square 6 on from the one before";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u20 (author not named): a line of squares curling and uncurling.";
    }

private:
    void dweet(float t) override {
        c.width |= 1;
        X = 960;
        Y = 700;
        for (i = 320; i-- != 0; fill_rect(X, Y, 7, 7)) {
            X += 6 * C(a = i / 50 - 9 * S(t / 4) * S(i / 10)), Y += 6 * S(a);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_curling_line() {
    return std::make_unique <curling_line>();
}

} // namespace demoscene
