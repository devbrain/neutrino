#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u10 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), dwitter.net's d/135 by
 *        icecuber: Pong: a ball bouncing round the court between two paddles that follow it.
 *
 * |v·t mod 2L - L| is a triangle wave, so the ball bounces off the walls with no state and no test,
 * and the paddles follow its Y, off by sines of its X, so they seem to chase it.
 */
class dweet_u10 final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "ball = (|139t mod 376 - 188|, |99t mod 176 - 88|)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u10 (d/135 by icecuber): Pong: a ball bouncing between two paddles that follow it.";
    }

private:
    void dweet(float t) override {
        c.width = 192;
        Y = A(M(t * 99, 176) - 88);
        X = A(M(t * 139, 376) - 188);
        fill_rect(X, Y + 7, 3, 3);
        fill_rect(187, Y + C(X / 39) * 29, 5, 20);
        fill_rect(0, Y - S(X / 29) * 22, 5, 20);
    }
};

} // namespace

std::unique_ptr <effect_base> make_dweet_u10() {
    return std::make_unique <dweet_u10>();
}

} // namespace demoscene
