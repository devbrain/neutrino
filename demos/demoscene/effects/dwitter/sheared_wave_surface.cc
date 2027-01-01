#include "dwitters.hh"
#include "dwitter_program.hh"

#include <euler/vector/vector.hh>

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u14 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a wave surface of 7-pixel squares, its height cos(x + t) + sin(y + t), seen
 *        from the side and sheared by sin t.
 *
 * Each grid point (i, j) gets the height cos(i + t) + sin(j + t) and is drawn at i + j·sin t
 * across, a shear standing in for a turn, and at its height up, with no depth, so the surface is
 * seen from the side. The sample's local array a, which hides the global, is point here.
 */
class sheared_wave_surface final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z = cos(x + t) + sin(y + t), screen = (960 + 150·(x + y·sin t), 540 - 150z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u14 (author not named): a wave surface seen from the side, sheared as it moves.";
    }

private:
    void dweet(float t) override {
        c.width ^= 0;
        d = 0.15;
        r = 4;
        for (i = -r; i < r; i += d) {
            for (j = -r; j < r; j += d) {
                const euler::vec3f point(i, j, static_cast <float>(C(i + t) + S(j + t)));
                fill_rect(960 + 150 * (C(0) * point[0] + S(t) * point[1]), 540 - 150 * point[2], 7, 7);
            }
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_sheared_wave_surface() {
    return std::make_unique <sheared_wave_surface>();
}

} // namespace demoscene
