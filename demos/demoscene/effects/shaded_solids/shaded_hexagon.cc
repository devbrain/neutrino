#include "solids.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
#include "../../raster/quad_filler.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief 3DHEXASH by Bas van Gaalen: a hexagonal solid turning and swinging across the screen,
 *        its five nearest faces shaded by their depth in greens.
 *
 * Each frame the program clears its screen, turns the solid's twelve corners by the tables of Bas's
 * THREEDEE unit, moves them back and forth with the first angle (by 128·sin across, by -64·cos up
 * and down and by -43·cos in depth), projects them through an eye 200 units away, sorts the ten
 * faces by the mean depth of their corners and fills the five nearest, far to near, in colour
 * depth + 55 (DAC entries 1 to 150 a ramp of green). The solid swings partly off the screen: the
 * program was a test of the unit's clipping fill, quad_filler's clipped one. The sort is u_3d's
 * quicksort, copied into the program.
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

    static constexpr int dist = 200;
    static constexpr std::array <std::array <std::size_t, 4>, 10> planes{{
        {0, 1, 7, 6}, {1, 2, 8, 7}, {9, 8, 2, 3}, {10, 9, 3, 4}, {10, 4, 5, 11},
        {6, 11, 5, 0}, {0, 1, 2, 5}, {5, 2, 3, 4}, {6, 7, 8, 11}, {11, 8, 9, 10}}};

    quad_filler m_polygon = quad_filler::clipped();
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

shaded_hexagon::shaded_hexagon()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 150; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i / 4));
    }
}

void shaded_hexagon::frame() {
    const u3d_tables& tables = threedee_tables();
    std::array <int, 12> xp{};
    std::array <int, 12> yp{};
    std::array <int, 12> z{};
    for (std::size_t n = 0; n < bas_hexagon_points.size(); ++n) {
        const auto& [px, py, pz] = bas_hexagon_points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, tables);
        z[n] = r.z() + tables.cosine[m_phix] / 3;
        const neutrino::point s = u3d_project({r.x(), r.y(), z[n]}, dist);
        xp[n] = 160 + tables.sine[m_phix] - s.x;
        yp[n] = 100 + tables.cosine[m_phix] / 2 - s.y;
    }
    const std::vector <face_depth> order = sort_faces(planes, z);
    for (std::size_t n = 5; n < order.size(); ++n) {
        const auto& p = planes[order[n].face];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, static_cast <std::uint8_t>(order[n].depth + 55));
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
