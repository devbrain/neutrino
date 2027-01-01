#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u09 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a ribbed ring of 2000 dots turning in perspective, its ribs a cosine of a sine
 *        round it.
 *
 * One counter gives both of the ring's angles: a, i/310 moved by the time, goes once round the ring
 * over the 2000 dots, and b = (i mod 50)/8 once round its tube every 50; the tube's radius
 * r = 25 + 9·cos(6·sin a) makes the ribs, and z = 2000/(o·sin a + 710), squared and halved, scales
 * both a dot's place and its side.
 */
class ribbed_ring final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "r = 25 + 9·cos(6·sin a), o = 200 + r·cos b, z = 2000/(o·sin a + 710)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u09 (author not named): a ribbed ring of dots turning in perspective.";
    }

private:
    void dweet(float t) override {
        c.width = 2000;
        q = c.width;
        i = q;
        for (; i-- != 0; z *= (z / 2), a = i / 310 - t, fill_rect(o * C(a) * z + q / 2, (r * S(b) + 190) * z, z, z)) {
            z = q / ((o = 2e2 + (r = 25 + 9 * C(6 * S(a))) * C(b = M(i, 50) / 8)) * S(a) + 710), a += 2 * t;
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_ribbed_ring() {
    return std::make_unique <ribbed_ring>();
}

} // namespace demoscene
