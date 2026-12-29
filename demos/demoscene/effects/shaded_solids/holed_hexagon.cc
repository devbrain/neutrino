#include "solid_fills.hh"
#include "solids.hh"
#include "../../bas_3d.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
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
 * @brief 3DHOLESH by Bas van Gaalen: 3DHEXASH's solid with two opposite sides left open,
 *        turning over a background of rings, every face filled far to near.
 *
 * The background is a page of its own, (x² + y²) mod 104 over DAC entries 151 to 254, a ramp of
 * teal; the squares are summed in Pascal's 16-bit words, so they wrap past 65535 and the rings
 * jump. Each frame the program copies the page to its screen, turns the solid's corners (its
 * cosine is its sine table read 192 entries on, modulo 255, not 256), moves them with the first
 * angle (by 64·sin across and by -43·cos in depth), projects them through an eye 200 units away,
 * sorts the eight faces by the mean depth of their corners and fills them all, far to near, in
 * colour depth + 75 (DAC entries 1 to 150 a ramp of brown); through the open sides the far faces
 * show. The fill is unclipped_polygon, the sort u_3d's quicksort, both copied into the program.
 */
class holed_hexagon final : public screen_effect {
public:
    holed_hexagon();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 64·sin φ + 200·x / (200 - z), over rings (x² + y²) mod 104";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DHOLESH: a hexagonal solid open on two sides, turning over rings, all its faces filled "
               "far to near.";
    }

private:
    void frame() override;
    [[nodiscard]] int sinus(std::uint8_t i) const { return m_stab[i]; }
    [[nodiscard]] int cosinus(std::uint8_t i) const { return m_stab[(i + 192U) % 255U]; }

    static constexpr int divd = 128;
    static constexpr int dist = 200;
    static constexpr std::array <std::array <int, 3>, 12> point{{
        {-20, -20, 30}, {20, -20, 30}, {40, -40, 0}, {20, -20, -30}, {-20, -20, -30}, {-40, -40, 0},
        {-20, 20, 30}, {20, 20, 30}, {40, 40, 0}, {20, 20, -30}, {-20, 20, -30}, {-40, 40, 0}}};
    static constexpr std::array <std::array <std::size_t, 4>, 8> planes{{
        {1, 2, 8, 7}, {9, 8, 2, 3}, {10, 4, 5, 11}, {6, 11, 5, 0},
        {0, 1, 2, 5}, {5, 2, 3, 4}, {6, 7, 8, 11}, {11, 8, 9, 10}}};

    std::array <std::uint8_t, screen_pixel_count> m_page{};
    std::array <int, 256> m_stab{};
    unclipped_polygon m_polygon;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 40;
};

holed_hexagon::holed_hexagon()
    : screen_effect(mode_13h, frame_start::keep) {
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128;
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * divd));
    }
    for (int i = 1; i <= 150; ++i) {
        screen().set_palette_color(i, dac_color(30 + i / 6, 20 + i / 7, 10 + i / 7));
    }
    for (int i = 1; i <= 104; ++i) {
        screen().set_palette_color(150 + i, dac_color(0, 20 + i / 4, 30 + i / 5));
    }
    for (std::size_t y = 0; y < screen_height; ++y) {
        for (std::size_t x = 0; x < screen_width; ++x) {
            const auto squares = static_cast <std::uint16_t>(x * x + y * y);
            m_page[y * screen_width + x] = static_cast <std::uint8_t>(151 + squares % 104);
        }
    }
}

void holed_hexagon::frame() {
    std::ranges::copy(m_page, screen().pixels().begin());
    std::array <int, 12> xp{};
    std::array <int, 12> yp{};
    std::array <int, 12> z{};
    for (std::size_t n = 0; n < point.size(); ++n) {
        const auto [px, py, pz] = point[n];
        const int i = (cosinus(m_phiy) * px - sinus(m_phiy) * pz) / divd;
        const int j = (cosinus(m_phiz) * py - sinus(m_phiz) * i) / divd;
        const int k = (cosinus(m_phiy) * pz + sinus(m_phiy) * px) / divd;
        const int x = (cosinus(m_phiz) * i + sinus(m_phiz) * py) / divd;
        const int y = (cosinus(m_phix) * j + sinus(m_phix) * k) / divd;
        z[n] = (cosinus(m_phix) * k - sinus(m_phix) * j) / divd + cosinus(m_phix) / 3;
        xp[n] = 160 + sinus(m_phix) / 2 + (-x * dist) / (z[n] - dist);
        yp[n] = 100 + (-y * dist) / (z[n] - dist);
    }
    std::array <int, 8> polyz{};
    std::array <int, 8> pind{};
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(polyz, pind);
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[static_cast <std::size_t>(pind[n])];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, static_cast <std::uint8_t>(polyz[n] + 75));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 3);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 4);
}

} // namespace

std::unique_ptr <effect_base> make_holed_hexagon() {
    return std::make_unique <holed_hexagon>();
}

} // namespace demoscene
