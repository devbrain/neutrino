#include "stars.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"
#include "../../x86_conversion.hh"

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
    struct star {
        float x = 0, y = 0, z = 0;
        float rx = 0, ry = 0, rz = 0;
        float sx = 0, sy = 0;
    };

    static constexpr int count = 1000;
    static constexpr float speed = 2;
    static constexpr int zmin = -250;
    static constexpr int zmax = 250;

    void frame() override;

    glibc_random m_random;
    std::array <star, count> m_stars{};          // the first is never used, as in the program
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
    float m_distance = 1.0;
};

tumbling_stars::tumbling_stars()
    : screen_effect(retro_320x240, frame_start::clear) {
    for (int i = 0; i < 64; ++i) {
        const auto v = static_cast <std::uint8_t>(i * 4);
        screen().set_palette_color(i, neutrino::color(v, v, v));
    }
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        m_stars[i].x = static_cast <float>(retro_below(m_random, width * 2) - width);
        m_stars[i].y = static_cast <float>(retro_below(m_random, height * 2) - height);
        m_stars[i].z = static_cast <float>(retro_below(m_random, zmax * 2) - zmax);
    }
}

void tumbling_stars::frame() {
    const double deltatime = retro_deltatime(time());
    // the library's floats, added to in double
    m_ax = static_cast <float>(m_ax + deltatime * speed);
    m_ay = static_cast <float>(m_ay + deltatime * speed);
    m_az = static_cast <float>(m_az + deltatime * speed);
    const auto pixels = screen().pixels();
    for (std::size_t i = 1; i < m_stars.size(); ++i) {
        star& v = m_stars[i];
        // RETRO_RotateVertex by three angles; the library is C++, so its cos and sin of a float
        // are the float ones
        v.ry = v.y * std::cos(m_ax) - v.z * std::sin(m_ax);
        v.rz = v.y * std::sin(m_ax) + v.z * std::cos(m_ax);
        v.rx = v.x * std::cos(m_ay) + v.rz * std::sin(m_ay);
        v.rz = v.x * -std::sin(m_ay) + v.rz * std::cos(m_ay);
        const float tmpx = v.rx * std::cos(m_az) - v.ry * std::sin(m_az);
        v.ry = v.rx * std::sin(m_az) + v.ry * std::cos(m_az);
        v.rx = tmpx;
        // RETRO_ProjectVertex, the eye 250 away
        constexpr int eye = 250;
        v.sx = static_cast <float>(width / 2) + (m_distance * v.rx * eye) / (m_distance * v.rz + eye);
        v.sy = static_cast <float>(height / 2) + (m_distance * v.ry * eye) / (m_distance * v.rz + eye);
        const int x = x86_int(v.sx);
        const int y = x86_int(v.sy);
        const auto z = static_cast <int>(-std::round(v.rz));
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
