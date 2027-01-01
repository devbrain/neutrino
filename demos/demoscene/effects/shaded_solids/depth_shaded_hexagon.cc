#include "solids.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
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
 * @brief Depth shading with a clipping fill: a hexagonal solid swinging off the screen's edges,
 *        its five nearest faces each in a green as light as the face is near.
 *
 * Each frame, on a cleared screen, the solid's twelve corners are turned by sine tables, moved
 * back and forth with the first angle (by 128·sin across, -64·cos up and down and -43·cos in
 * depth) and projected through an eye 200 units away; the ten faces are sorted by the mean depth
 * of their corners and the five nearest filled far to near in colour depth + 55, of DAC entries 1
 * to 150, a ramp of green. The fill clips each row at the screen's edges, which the solid swings
 * past.
 *
 * Port notes: 3DHEXASH by Bas van Gaalen, a test of his unit's clipping fill; the fill and the
 * sort are copies of his units'.
 */
class depth_shaded_hexagon final : public screen_effect {
public:
    depth_shaded_hexagon();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 128·sin φ + 200·x / (200 - z); the 5 nearest faces, colour = depth + 55";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DHEXASH: a hexagonal solid swinging across the screen and off its edges, shaded in greens.";
    }

private:
    void frame() override;

    static constexpr std::array <std::array <std::size_t, 4>, 10> planes{{
        {0, 1, 7, 6}, {1, 2, 8, 7}, {9, 8, 2, 3}, {10, 9, 3, 4}, {10, 4, 5, 11},
        {6, 11, 5, 0}, {0, 1, 2, 5}, {5, 2, 3, 4}, {6, 7, 8, 11}, {11, 8, 9, 10}}};

    quad_filler m_polygon = quad_filler::clipped();
    byte_angles m_angles{};
};

depth_shaded_hexagon::depth_shaded_hexagon()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 150; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i / 4));
    }
}

void depth_shaded_hexagon::frame() {
    const trig_tables& tables = negated_cosine_tables();
    std::array <int, 12> screen_x{};
    std::array <int, 12> screen_y{};
    std::array <int, 12> z{};
    const neutrino::point centre = screen().centre();
    for (std::size_t n = 0; n < hexagon_ring_points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(hexagon_ring_points[n], m_angles, tables);
        z[n] = r.z() + tables.cosine[m_angles.x] / 3;
        const neutrino::point s = perspective_project({r.x(), r.y(), z[n]}, eye_distance);
        screen_x[n] = centre.x + tables.sine[m_angles.x] - s.x;
        screen_y[n] = centre.y + tables.cosine[m_angles.x] / 2 - s.y;
    }
    const std::vector <face_depth> order = sort_faces(planes, z);
    for (std::size_t n = 5; n < order.size(); ++n) {
        const auto& p = planes[order[n].face];
        m_polygon.fill(screen().pixels(), {screen_x[p[0]], screen_x[p[1]], screen_x[p[2]], screen_x[p[3]]},
                       {screen_y[p[0]], screen_y[p[1]], screen_y[p[2]], screen_y[p[3]]},
                       static_cast <std::uint8_t>(order[n].depth + 55));
    }
    m_angles.advance(1, 2, -3);
}

} // namespace

std::unique_ptr <effect_base> make_depth_shaded_hexagon() {
    return std::make_unique <depth_shaded_hexagon>();
}

} // namespace demoscene
