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
 * @brief Filled faces on a screen never cleared: a cube's three nearest faces filled, and erased
 *        the next frame by filling them again in black.
 *
 * A cube never shows more than three faces, so the three nearest by depth are the ones seen. Each
 * frame the three faces filled the frame before are filled again in black, at the corners they
 * had then; the corners are turned by sine and cosine tables and projected through an eye 150
 * units away, the faces sorted by the mean depth of their corners, and the three nearest filled
 * far to near, face n in colour n + 1, a blue-grey each.
 *
 * Port notes: 3DCUBE by Bas van Gaalen; its fill and its sort are copies of his units'.
 */
class filled_cube final : public screen_effect {
public:
    filled_cube();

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

    static constexpr int cube_eye_distance = 150;   // the program's dist, nearer than u_3d's 200

    std::array <int, 8> m_screen_x{};
    std::array <int, 8> m_screen_y{};
    std::vector <face_depth> m_order = std::vector <face_depth>(cube_faces.size());
    quad_filler m_polygon = quad_filler::clipped();
    byte_angles m_angles{};
};

filled_cube::filled_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 0; i < 6; ++i) {
        screen().set_palette_color(i + 1, dac_color(10 + i * 2, 20 + i * 2, 30 + i * 2));
    }
}

void filled_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = cube_faces[m_order[n].face];
    m_polygon.fill(screen().pixels(), {m_screen_x[p[0]], m_screen_x[p[1]], m_screen_x[p[2]], m_screen_x[p[3]]},
                   {m_screen_y[p[0]], m_screen_y[p[1]], m_screen_y[p[2]], m_screen_y[p[3]]}, c);
}

void filled_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> z{};
    const neutrino::point centre = screen().centre();
    for (std::size_t n = 0; n < cube_60_points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(cube_60_points[n], m_angles, negated_cosine_tables());
        const neutrino::point s = perspective_project(r, cube_eye_distance);
        m_screen_x[n] = centre.x - s.x;
        m_screen_y[n] = centre.y - s.y;
        z[n] = r.z();
    }
    m_order = sort_faces(cube_faces, z);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_order[n].face + 1));
    }
    m_angles.advance(2, 3, -2);
}

} // namespace

std::unique_ptr <effect_base> make_filled_cube() {
    return std::make_unique <filled_cube>();
}

} // namespace demoscene
