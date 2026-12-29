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
 * @brief 3DL4A by Bas van Gaalen: the letters L4A, flat polygons in one colour, turning in 3D and
 *        wandering round an ellipse.
 *
 * Each frame the program turns the letters' 28 corners, moves them round an ellipse with the
 * first angle (by -64·cos across and 43·sin down), projects them
 * through an eye 200 units away, sorts the nine polygons by the mean depth of their corners and
 * fills them far to near, all in DAC entry 1, a violet blue. The program draws in the VGA's
 * unchained mode on two pages of 320x200, clearing each before it draws, and waits for the
 * retrace: one frame a retrace, as here. Its fill is clipped_polygon, the sort u_3d's quicksort,
 * both copied into the program. A letter seen edge-on with its corners all on one row sets only
 * the first end of that row, so the row reaches to where the polygon before left its second.
 */
class polygoned_l4a final : public screen_effect {
public:
    polygoned_l4a();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 200·(x - 64·cos φ) / (200 - z), y' = 100 + 200·(y + 43·sin φ) / (200 - z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DL4A: the letters L4A, flat polygons turning and wandering round an ellipse.";
    }

private:
    void frame() override;

    static constexpr int divd = 128;
    static constexpr int dist = 200;
    static constexpr std::array <std::array <int, 3>, 28> point{{
        // L
        {-50, -25, 0}, {-20, -25, 0}, {-20, -15, 0}, {-40, -15, 0}, {-40, 25, 0}, {-50, 25, 0},
        // 4
        {-10, -25, 0}, {0, -25, 0}, {0, 25, 0}, {-10, 25, 0}, {-8, 5, 0}, {-20, 5, 0}, {-20, 25, 0},
        {-30, 25, 0}, {-30, -5, 0}, {-8, -5, 0},
        // A
        {10, -25, 0}, {20, -25, 0}, {18, -5, 0}, {32, -5, 0}, {30, -25, 0}, {40, -25, 0}, {40, 25, 0},
        {10, 25, 0}, {18, 5, 0}, {32, 5, 0}, {30, 15, 0}, {20, 15, 0}}};
    static constexpr std::array <std::array <std::size_t, 4>, 9> planes{{
        {0, 1, 2, 3}, {0, 3, 4, 5},
        {6, 7, 8, 9}, {14, 15, 10, 11}, {14, 11, 12, 13},
        {16, 17, 27, 23}, {27, 26, 22, 23}, {20, 21, 22, 26}, {18, 19, 25, 24}}};

    std::array <int, 256> m_ctab{};
    std::array <int, 256> m_stab{};
    clipped_polygon m_polygon;
    std::uint8_t m_phix = 30;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

polygoned_l4a::polygoned_l4a()
    : screen_effect(mode_13h, frame_start::clear) {
    screen().set_palette_color(1, dac_color(25, 20, 60));
    for (std::size_t i = 0; i < 256; ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128;
        m_ctab[i] = static_cast <int>(std::lround(-std::cos(angle) * divd));
        m_stab[i] = static_cast <int>(std::lround(std::sin(angle) * divd));
    }
}

void polygoned_l4a::frame() {
    std::array <int, 28> xp{};
    std::array <int, 28> yp{};
    std::array <int, 28> z{};
    for (std::size_t n = 0; n < point.size(); ++n) {
        const auto [px, py, pz] = point[n];
        const int i = (m_ctab[m_phiy] * px - m_stab[m_phiy] * pz) / divd;
        const int j = (m_ctab[m_phiz] * py - m_stab[m_phiz] * i) / divd;
        const int k = (m_ctab[m_phiy] * pz + m_stab[m_phiy] * px) / divd;
        const int x = (m_ctab[m_phiz] * i + m_stab[m_phiz] * py) / divd + m_ctab[m_phix] / 2;
        const int y = (m_ctab[m_phix] * j + m_stab[m_phix] * k) / divd + m_stab[m_phix] / 3;
        z[n] = (m_ctab[m_phix] * k - m_stab[m_phix] * j) / divd;
        xp[n] = 160 + (-x * dist) / (z[n] - dist);
        yp[n] = 100 + (-y * dist) / (z[n] - dist);
    }
    std::array <int, 9> polyz{};
    std::array <int, 9> pind{};
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(polyz, pind);
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[static_cast <std::size_t>(pind[n])];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, 1);
    }
    m_phix = static_cast <std::uint8_t>(m_phix - 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy - 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz + 2);
}

} // namespace

std::unique_ptr <effect_base> make_polygoned_l4a() {
    return std::make_unique <polygoned_l4a>();
}

} // namespace demoscene
