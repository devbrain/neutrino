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
 * @brief 3DCUBE by Bas van Gaalen: a cube turning about three axes, its three nearest faces
 *        filled, each in its own blue-grey, in mode 13h.
 *
 * Each frame the program first fills the three faces it filled the frame before again, in black,
 * then turns the corners by its sine and cosine tables, projects them through an eye 150 units
 * away and sorts the faces by the mean depth of their corners, and fills the three nearest, far
 * to near, face n in colour n + 1. The screen is never cleared. The fill is clipped_polygon, the
 * sort u_3d's quicksort, both copied into the program. The program shows how long a frame takes
 * as a bar in the border, which the port does not draw.
 */
class polygoned_cube final : public screen_effect {
public:
    polygoned_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 150·x / (150 - z), y' = 100 + 150·y / (150 - z); the 3 nearest faces";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DCUBE: a turning cube, its three nearest faces filled in blue-greys, the faces of the frame "
               "before filled in black.";
    }

private:
    void frame() override;
    /// Fills the face @p n places from the farthest in colour @p c.
    void fill_face(std::size_t n, std::uint8_t c);

    static constexpr int divd = 128;
    static constexpr int dist = 150;
    static constexpr std::array <std::array <int, 3>, 8> point{{
        {-30, -30, -30}, {-30, -30, 30}, {30, -30, 30}, {30, -30, -30},
        {-30, 30, -30}, {-30, 30, 30}, {30, 30, 30}, {30, 30, -30}}};
    static constexpr std::array <std::array <std::size_t, 4>, 6> planes{{
        {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};

    std::array <int, 256> m_ctab{};
    std::array <int, 256> m_stab{};
    std::array <int, 8> m_xp{};
    std::array <int, 8> m_yp{};
    std::array <int, 6> m_polyz{};
    std::array <int, 6> m_pind{};
    clipped_polygon m_polygon;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

polygoned_cube::polygoned_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 0; i < 6; ++i) {
        screen().set_palette_color(i + 1, dac_color(10 + i * 2, 20 + i * 2, 30 + i * 2));
    }
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128;
        m_ctab[i] = static_cast <int>(std::lround(-std::cos(angle) * divd));
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * divd));
    }
}

void polygoned_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = planes[static_cast <std::size_t>(m_pind[n])];
    m_polygon.fill(screen().pixels(), {m_xp[p[0]], m_xp[p[1]], m_xp[p[2]], m_xp[p[3]]},
                   {m_yp[p[0]], m_yp[p[1]], m_yp[p[2]], m_yp[p[3]]}, c);
}

void polygoned_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> z{};
    for (std::size_t n = 0; n < point.size(); ++n) {
        const auto [px, py, pz] = point[n];
        const int i = (m_ctab[m_phiy] * px - m_stab[m_phiy] * pz) / divd;
        const int j = (m_ctab[m_phiz] * py - m_stab[m_phiz] * i) / divd;
        const int k = (m_ctab[m_phiy] * pz + m_stab[m_phiy] * px) / divd;
        const int x = (m_ctab[m_phiz] * i + m_stab[m_phiz] * py) / divd;
        const int y = (m_ctab[m_phix] * j + m_stab[m_phix] * k) / divd;
        z[n] = (m_ctab[m_phix] * k - m_stab[m_phix] * j) / divd;
        m_xp[n] = 160 + (-x * dist) / (z[n] - dist);
        m_yp[n] = 100 + (-y * dist) / (z[n] - dist);
    }
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        m_polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        m_pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(m_polyz, m_pind);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_pind[n] + 1));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 3);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 2);
}

} // namespace

std::unique_ptr <effect_base> make_polygoned_cube() {
    return std::make_unique <polygoned_cube>();
}

} // namespace demoscene
