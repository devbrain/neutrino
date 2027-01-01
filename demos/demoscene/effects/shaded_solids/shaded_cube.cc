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
 * @brief Depth shading: a cube's three nearest faces each filled in a blue as light as the face is
 *        near.
 *
 * As in 3DCUBE, each frame the three faces of the frame before are filled again in black on a
 * screen never cleared, the corners turned one step a frame about each axis and projected through
 * an eye 150 units away, the faces sorted by the mean depth of their corners and the three nearest
 * filled far to near; here a face's colour is its depth + 25, of DAC entries 1 to 63, a ramp of
 * blue.
 *
 * Port notes: 3DCUBESH by Bas van Gaalen; its fill and its sort are copies of his units'. Its
 * cosine is its sine table read 192 entries on, modulo 255, not 256: from step 63 on a step ahead.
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

    static constexpr int dist = 150;

    std::array <int, 8> m_xp{};
    std::array <int, 8> m_yp{};
    std::vector <face_depth> m_order = std::vector <face_depth>(cube_faces.size());
    quad_filler m_polygon = quad_filler::unclipped();
    byte_angles m_angles{};
};

shaded_cube::shaded_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 1; i <= 63; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i));
    }
}

void shaded_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = cube_faces[m_order[n].face];
    m_polygon.fill(screen().pixels(), {m_xp[p[0]], m_xp[p[1]], m_xp[p[2]], m_xp[p[3]]},
                   {m_yp[p[0]], m_yp[p[1]], m_yp[p[2]], m_yp[p[3]]}, c);
}

void shaded_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> zp{};
    const neutrino::point centre = screen().centre();
    for (std::size_t n = 0; n < cube_60_points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(cube_60_points[n], m_angles, wrapped_cosine_tables());
        const neutrino::point s = perspective_project(r, dist);
        m_xp[n] = centre.x - s.x;
        m_yp[n] = centre.y - s.y;
        zp[n] = r.z();
    }
    m_order = sort_faces(cube_faces, zp);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_order[n].depth + 25));
    }
    m_angles.advance(1, 1, -1);
}

} // namespace

std::unique_ptr <effect_base> make_shaded_cube() {
    return std::make_unique <shaded_cube>();
}

} // namespace demoscene
