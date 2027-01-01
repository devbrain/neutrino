#include "dwitters.hh"
#include "dwitter_program.hh"

#include <cmath>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u17 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a staircase of 50 steps scrolling down, and a square hopping on it.
 *
 * o = (-t mod 1)·50 slides the steps up to the left by up to one pair of them and jumps back each
 * second, where the stairs look the same, so they scroll without end; the square rides them with
 * fmod(-50t, 50), drops 50 at each jump and hops with 99·sin 6t.
 */
class hopping_stairs final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "step i at 25i + 50·(-t mod 1), the square at 590 + min(99·sin 6t, -50t mod 50)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u17 (author not named): a staircase scrolling down, a square hopping on it.";
    }

private:
    void dweet(float t) override {
        c.width = 2000;
        n = 50;
        v = 25;
        for (i = 0; i < n; i++) {
            o = M(-t, 1) * n;
            q = i * v + o;
            fill_rect(q, q, M(i, 2) != 0 ? n : v, M(i, 2) != 0 ? v : n);
            fill_rect(620, 590 + std::fmin(S(t * 6) * 99, M(-t * n, n)), n, n);
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_hopping_stairs() {
    return std::make_unique <hopping_stairs>();
}

} // namespace demoscene
