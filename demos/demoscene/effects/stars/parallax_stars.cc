#include "stars.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point3.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A parallax starfield: stars in three layers moving sideways, each layer faster and
 *        brighter than the one behind it, so they seem to lie at three depths.
 *
 * 999 stars have random places and a layer z of 1, 2 or 3. Each frame the screen is cleared and
 * each star moves z pixels to the right, wrapping round at the right edge, and is drawn in a grey
 * of 15.75·z out of 63.
 *
 * Port notes: stars by Johan Gardhage (retro-demoeffects).
 */
class parallax_stars final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    parallax_stars();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x ← (x + z) mod 320, z ∈ {1, 2, 3}, colour = 15.75·z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "stars.cpp: three layers of stars scrolling right at one, two and three pixels a frame.";
    }

private:
    static constexpr int count = 1000;
    static constexpr int z_min = 1;
    static constexpr int z_max = 3;

    void frame() override;

    glibc_random m_random;
    std::array <euler::point3i, count> m_stars{};  // the first is never used, as in the program
};

parallax_stars::parallax_stars()
    : screen_effect(window_320x240, frame_start::clear) {
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(i, i, i));
    }
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        m_stars[i].x = random_scaled(m_random, width);
        m_stars[i].y = random_scaled(m_random, height);
        m_stars[i].z = random_scaled(m_random, z_max) + z_min;
    }
}

void parallax_stars::frame() {
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        euler::point3i& s = m_stars[i];
        s.x = static_cast <int>(static_cast <unsigned>(s.x + s.z) % static_cast <unsigned>(width));
        const auto color = static_cast <int>(s.z * (63.0 / (z_max + z_min)));
        screen().draw_point(s.x, s.y, static_cast <std::uint8_t>(color));
    }
}

} // namespace

std::unique_ptr <effect_base> make_parallax_stars() {
    return std::make_unique <parallax_stars>();
}

} // namespace demoscene
