#include "solid_fills.hh"
#include "solids.hh"
#include "../../bas_3d.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief 3DHEXASH by Bas van Gaalen: a hexagonal solid turning and swinging across the screen,
 *        its five nearest faces shaded by their depth in greens.
 *
 * Each frame the program clears its screen, turns the solid's twelve corners by the tables of
 * Bas's THREEDEE unit, moves them back and forth with the first angle (by 128·sin across, by
 * -64·cos up and down and by -43·cos in depth), projects them
 * through an eye 200 units away, sorts the ten faces by the mean depth of their corners and
 * fills the five nearest, far to near, in colour depth + 55 (DAC entries 1 to 150 a ramp of
 * green). The solid swings partly off the screen: the program was a test of the unit's
 * clipping fill, clipped_polygon. The sort is u_3d's quicksort, copied into the program.
 */
class shaded_hexagon final : public screen_effect {
public:
    shaded_hexagon();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 128·sin φ + 200·x / (200 - z); the 5 nearest faces, colour = depth + 55";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DHEXASH: a hexagonal solid swinging across the screen and off its edges, shaded in greens.";
    }

private:
    void frame() override;

    static constexpr int divd = 128;
    static constexpr int dist = 200;
    static constexpr std::array <std::array <int, 3>, 12> point{{
        {-20, -20, 30}, {20, -20, 30}, {40, -40, 0}, {20, -20, -30}, {-20, -20, -30}, {-40, -40, 0},
        {-20, 20, 30}, {20, 20, 30}, {40, 40, 0}, {20, 20, -30}, {-20, 20, -30}, {-40, 40, 0}}};
    static constexpr std::array <std::array <std::size_t, 4>, 10> planes{{
        {0, 1, 7, 6}, {1, 2, 8, 7}, {9, 8, 2, 3}, {10, 9, 3, 4}, {10, 4, 5, 11},
        {6, 11, 5, 0}, {0, 1, 2, 5}, {5, 2, 3, 4}, {6, 7, 8, 11}, {11, 8, 9, 10}}};

    std::array <int, 256> m_ctab{};
    std::array <int, 256> m_stab{};
    clipped_polygon m_polygon;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

shaded_hexagon::shaded_hexagon()
    : screen_effect(mode_13h, frame_start::clear) {
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128;
        m_ctab[i] = static_cast <int>(std::lround(-std::cos(angle) * divd));
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * divd));
    }
    for (int i = 1; i <= 150; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i / 4));
    }
}

void shaded_hexagon::frame() {
    std::array <int, 12> xp{};
    std::array <int, 12> yp{};
    std::array <int, 12> z{};
    for (std::size_t n = 0; n < point.size(); ++n) {
        const auto [px, py, pz] = point[n];
        const int i = (m_ctab[m_phiy] * px - m_stab[m_phiy] * pz) / divd;
        const int j = (m_ctab[m_phiz] * py - m_stab[m_phiz] * i) / divd;
        const int k = (m_ctab[m_phiy] * pz + m_stab[m_phiy] * px) / divd;
        const int x = (m_ctab[m_phiz] * i + m_stab[m_phiz] * py) / divd;
        const int y = (m_ctab[m_phix] * j + m_stab[m_phix] * k) / divd;
        z[n] = (m_ctab[m_phix] * k - m_stab[m_phix] * j) / divd + m_ctab[m_phix] / 3;
        xp[n] = 160 + m_stab[m_phix] + (-x * dist) / (z[n] - dist);
        yp[n] = 100 + m_ctab[m_phix] / 2 + (-y * dist) / (z[n] - dist);
    }
    std::array <int, 10> polyz{};
    std::array <int, 10> pind{};
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(polyz, pind);
    for (std::size_t n = 5; n < 10; ++n) {
        const auto& p = planes[static_cast <std::size_t>(pind[n])];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, static_cast <std::uint8_t>(polyz[n] + 55));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 3);
}

} // namespace

std::unique_ptr <effect_base> make_shaded_hexagon() {
    return std::make_unique <shaded_hexagon>();
}

} // namespace demoscene
