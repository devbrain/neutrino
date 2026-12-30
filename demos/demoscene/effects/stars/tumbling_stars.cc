#include "stars.hh"
#include "../../geometry/retro_model.hh"
#include "../../runtime/glibc_random.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief stars3 by Johan Gardhage (retro-demoeffects): a cube of 999 stars turning about all
 *        three axes at two radians a second, seen in perspective, the nearer the brighter; the
 *        nearest, within 100 of the eye, are not drawn.
 *
 * A star by the eye's plane projects to an infinite or huge position, whose conversion to an
 * integer C leaves undefined; the x86 build gives the lowest int, which puts the star off the
 * screen, and so does the port.
 */
class tumbling_stars final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    tumbling_stars();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P' = Rz(2t)·Ry(2t)·Rx(2t)·P, (x, y) = (160, 120) + 250·P'xy / (P'z + 250), c = 0.126·(250 - z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "stars3.cpp: a cube of stars tumbling about three axes, the nearer the brighter.";
    }

private:
    static constexpr int count = 1000;
    static constexpr float speed = 2;
    static constexpr int zmin = -250;
    static constexpr int zmax = 250;

    void frame() override;

    glibc_random m_random;
    std::array <retro_model::vertex, count> m_stars{};  // the first is never used, as in the program
    retro_angles m_angles;
    float m_distance = 1.0;
};

tumbling_stars::tumbling_stars()
    : screen_effect(retro_320x240, frame_start::clear) {
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(i, i, i));
    }
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        m_stars[i].position.x = static_cast <float>(retro_below(m_random, width * 2) - width);
        m_stars[i].position.y = static_cast <float>(retro_below(m_random, height * 2) - height);
        m_stars[i].position.z = static_cast <float>(retro_below(m_random, zmax * 2) - zmax);
    }
}

void tumbling_stars::frame() {
    const double deltatime = retro_deltatime(time());
    m_angles.advance(deltatime, speed);
    const retro_turn turn = retro_turn::of(m_angles);
    const auto pixels = screen().pixels();
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        retro_model::vertex& v = m_stars[i];
        rotate_vertex(v, turn);
        project_vertex(v, m_distance, width / 2, height / 2, 250);
        const int x = x86_int(v.screen.x);
        const int y = x86_int(v.screen.y);
        const auto z = static_cast <int>(-std::round(v.turned.z));
        if (x >= 0 && x < width && y >= 0 && y < height && z < 150) {
            const auto color = static_cast <int>((z + std::abs(zmin)) * (63.0 / (std::abs(zmin) + zmax)));
            pixels[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_tumbling_stars() {
    return std::make_unique <tumbling_stars>();
}

} // namespace demoscene
