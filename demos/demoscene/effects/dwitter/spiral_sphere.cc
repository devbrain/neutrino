#include "dwitters.hh"
#include "dwitter_program.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief u05 of Pierre-Jean Turpeau's dwitter sample (oldskewlish), a dweet the sample names no
 *        author for: a ball of 1920 dots wound round a sphere in a spiral, turning, the nearer dots
 *        larger.
 *
 * One float a counts down from 1920 to 0, where the test's last comma term, e = sin a·sin b, ends
 * the loop; with b = 1.2502a the point (cos a·sin b, sin a·sin b, cos b) winds round the sphere in
 * a spiral, l = cos t and m = sin t turn it, and h = 900/(2 + depth) scales both its place and its
 * size.
 */
class spiral_sphere final : public dwitter_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(d, e) = (cos a, sin a)·sin(1.2502a), turned by t, size 900/(2 + depth)/40 - 5";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dwitter u05 (author not named): a ball of dots wound round a sphere in a spiral, turning.";
    }

private:
    void dweet(float t) override {
        for (a = static_cast <float>(c.width |= 0);
             (l = C(t), m = S(t), d = C(a) * S(b = a * 1.2502), e = S(a--) * S(b)) != 0;
             i = h / 40 - 5, fill_rect((d * l + e * m) * h + 960, C(b) * h + 540 * arf, i, i)) {
            h = 900 / (2 + (e * l - d * m));
        }
    }
};

} // namespace

std::unique_ptr <effect_base> make_spiral_sphere() {
    return std::make_unique <spiral_sphere>();
}

} // namespace demoscene
