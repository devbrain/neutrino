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
 * @brief 3DCUBE by Bas van Gaalen: a cube turning about three axes, its three nearest faces
 *        filled, each in its own blue-grey, in mode 13h.
 *
 * Each frame the program first fills the three faces it filled the frame before again, in black,
 * then turns the corners by its sine and cosine tables, projects them through an eye 150 units away
 * and sorts the faces by the mean depth of their corners, and fills the three nearest, far to near,
 * face n in colour n + 1. The screen is never cleared. The fill is quad_filler's clipped one, the
 * sort u_3d's quicksort, both copied into the program. The program shows how long a frame takes as
 * a bar in the border, which the port does not draw.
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

    static constexpr int dist = 150;

    std::array <int, 8> m_xp{};
    std::array <int, 8> m_yp{};
    std::vector <face_depth> m_order = std::vector <face_depth>(bas_cube_faces.size());
    quad_filler m_polygon = quad_filler::clipped();
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

polygoned_cube::polygoned_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 0; i < 6; ++i) {
        screen().set_palette_color(i + 1, dac_color(10 + i * 2, 20 + i * 2, 30 + i * 2));
    }
}

void polygoned_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = bas_cube_faces[m_order[n].face];
    m_polygon.fill(screen().pixels(), {m_xp[p[0]], m_xp[p[1]], m_xp[p[2]], m_xp[p[3]]},
                   {m_yp[p[0]], m_yp[p[1]], m_yp[p[2]], m_yp[p[3]]}, c);
}

void polygoned_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> z{};
    for (std::size_t n = 0; n < bas_cube_points.size(); ++n) {
        const auto& [px, py, pz] = bas_cube_points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, threedee_tables());
        const neutrino::point s = u3d_project(r, dist);
        m_xp[n] = 160 - s.x;
        m_yp[n] = 100 - s.y;
        z[n] = r.z();
    }
    m_order = sort_faces(bas_cube_faces, z);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_order[n].face + 1));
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
