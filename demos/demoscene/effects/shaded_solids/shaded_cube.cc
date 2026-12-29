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
 * @brief 3DCUBESH by Bas van Gaalen: 3DCUBE's cube, its three nearest faces shaded by their depth
 *        in blues.
 *
 * The program is 3DCUBE's with the faces' colours from their mean depth (colour depth + 25,
 * DAC entries 1 to 63 a ramp of blue), turning one step a frame about each axis. Its cosine is
 * its sine table read 192 entries on, modulo 255, not 256: from step 63 on a step ahead. Each
 * frame it fills the three faces of the frame before in black and never clears the screen; the
 * fill is unclipped_polygon, the sort u_3d's quicksort, both copied into the program.
 */
class shaded_cube final : public screen_effect {
public:
    shaded_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 150·x / (150 - z), y' = 100 + 150·y / (150 - z); colour = depth + 25";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DCUBESH: the turning cube's three nearest faces in blues, the nearer the lighter.";
    }

private:
    void frame() override;
    /// Fills the face @p n places from the farthest in colour @p c.
    void fill_face(std::size_t n, std::uint8_t c);
    [[nodiscard]] int sinus(std::uint8_t i) const { return m_stab[i]; }
    [[nodiscard]] int cosinus(std::uint8_t i) const { return m_stab[(i + 192U) % 255U]; }

    static constexpr int divd = 128;
    static constexpr int dist = 150;
    static constexpr std::array <std::array <int, 3>, 8> point{{
        {-30, -30, -30}, {-30, -30, 30}, {30, -30, 30}, {30, -30, -30},
        {-30, 30, -30}, {-30, 30, 30}, {30, 30, 30}, {30, 30, -30}}};
    static constexpr std::array <std::array <std::size_t, 4>, 6> planes{{
        {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};

    std::array <int, 256> m_stab{};
    std::array <int, 8> m_xp{};
    std::array <int, 8> m_yp{};
    std::array <int, 6> m_polyz{};
    std::array <int, 6> m_pind{};
    unclipped_polygon m_polygon;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

shaded_cube::shaded_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128;
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * divd));
    }
    for (int i = 1; i <= 63; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i));
    }
}

void shaded_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = planes[static_cast <std::size_t>(m_pind[n])];
    m_polygon.fill(screen().pixels(), {m_xp[p[0]], m_xp[p[1]], m_xp[p[2]], m_xp[p[3]]},
                   {m_yp[p[0]], m_yp[p[1]], m_yp[p[2]], m_yp[p[3]]}, c);
}

void shaded_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> zp{};
    for (std::size_t n = 0; n < point.size(); ++n) {
        const auto [px, py, pz] = point[n];
        const int i = (cosinus(m_phiy) * px - sinus(m_phiy) * pz) / divd;
        const int j = (cosinus(m_phiz) * py - sinus(m_phiz) * i) / divd;
        const int k = (cosinus(m_phiy) * pz + sinus(m_phiy) * px) / divd;
        const int x = (cosinus(m_phiz) * i + sinus(m_phiz) * py) / divd;
        const int y = (cosinus(m_phix) * j + sinus(m_phix) * k) / divd;
        zp[n] = (cosinus(m_phix) * k - sinus(m_phix) * j) / divd;
        m_xp[n] = 160 + (-x * dist) / (zp[n] - dist);
        m_yp[n] = 100 + (-y * dist) / (zp[n] - dist);
    }
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        m_polyz[n] = (zp[p[0]] + zp[p[1]] + zp[p[2]] + zp[p[3]]) / 4;
        m_pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(m_polyz, m_pind);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_polyz[n] + 25));
    }
    ++m_phix;
    ++m_phiy;
    --m_phiz;
}

} // namespace

std::unique_ptr <effect_base> make_shaded_cube() {
    return std::make_unique <shaded_cube>();
}

} // namespace demoscene
