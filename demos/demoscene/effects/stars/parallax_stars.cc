#include "stars.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief stars by Johan Gardhage (retro-demoeffects): a horizontal parallax starfield, 999
 *        stars in three layers moving right one, two and three pixels a frame, the nearer the
 *        brighter, wrapping round the screen.
 */
class parallax_stars final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    parallax_stars();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x ← (x + z) mod 320, z ∈ {1, 2, 3}, colour = 15.75·z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "stars.cpp: three layers of stars scrolling right at one, two and three pixels a frame.";
    }

private:
    struct star {
        int x = 0;
        int y = 0;
        int z = 0;
    };

    static constexpr int count = 1000;
    static constexpr int z_min = 1;
    static constexpr int z_max = 3;

    void frame() override;

    glibc_random m_random;
    std::array <star, count> m_stars{};          // the first is never used, as in the program
};

parallax_stars::parallax_stars()
    : screen_effect(retro_320x240, frame_start::clear) {
    for (int i = 0; i < 64; ++i) {
        const auto v = static_cast <std::uint8_t>(i * 4);
        screen().set_palette_color(i, neutrino::color(v, v, v));
    }
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        m_stars[i].x = retro_below(m_random, width);
        m_stars[i].y = retro_below(m_random, height);
        m_stars[i].z = retro_below(m_random, z_max) + z_min;
    }
}

void parallax_stars::frame() {
    const auto pixels = screen().pixels();
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        star& s = m_stars[i];
        s.x = static_cast <int>(static_cast <unsigned>(s.x + s.z) % static_cast <unsigned>(width));
        if (s.x >= 0 && s.x < width && s.y >= 0 && s.y < height) {
            const auto color = static_cast <int>(s.z * (63.0 / (z_max + z_min)));
            pixels[static_cast <std::size_t>(s.y * width + s.x)] = static_cast <std::uint8_t>(color);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_parallax_stars() {
    return std::make_unique <parallax_stars>();
}

} // namespace demoscene
