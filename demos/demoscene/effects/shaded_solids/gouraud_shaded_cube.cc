#include "solids.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
#include "../../raster/retro_poly.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Gouraud shading by depth: each corner of a cube of twelve triangles coloured by its
 *        depth, the colours blended across the triangles.
 *
 * Each frame, on a cleared screen, the cube's corners are turned in floating point, by steps of 1,
 * 2 and -3 a frame about x, y and z, and projected 60 away; a corner's colour is 15 + its depth /
 * 1.2, rounded, of a ramp of blues that darkens with the depth (DAC entries 1 to 31). The
 * triangles that face the viewer are filled with their corners' colours blended along the edges
 * and across each row.
 *
 * Port notes: 3D_TMAP1 by Jeroen Bouwens, on Bas van Gaalen's units. The blending fill is the
 * gallery's, from Johan Gardhage's RETRO library, in place of Bas's unit's.
 */
class gouraud_shaded_cube final : public screen_effect {
public:
    gouraud_shaded_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 400·x / (z + 60), corner colour 15 + round(z / 1.2), blended across each triangle";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D_TMAP1: a cube turning, each corner a blue as dark as it is far, the colours blended across "
               "its faces.";
    }

private:
    void frame() override;

    static constexpr int depth = 400;

    u3d_angles m_angles{};
};

gouraud_shaded_cube::gouraud_shaded_cube()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 31; ++i) {
        screen().set_palette_color(i, dac_color(8 - (i >> 2), 16 - (i >> 1), 32 - i));
    }
}

void gouraud_shaded_cube::frame() {
    const neutrino::point centre = screen().centre();
    std::array <u3d_tmap_corner, 8> corners{};
    for (std::size_t i = 0; i < bas_tmap_cube_points.size(); ++i) {
        const mesh_point& p = bas_tmap_cube_points[i];
        const euler::vec3d r = u3d_rotate_real({double(p.x()), double(p.y()), double(p.z())}, m_angles);
        corners[i] = u3d_tmap_project(r, depth, centre);
    }
    for (const auto& [p0, p1, p2] : bas_tmap_cube_faces) {
        if (u3d_faces_front(corners[p0].screen, corners[p1].screen, corners[p2].screen)) {
            const auto corner = [&corners](std::size_t p) {
                const u3d_tmap_corner& k = corners[p];
                return retro_poly::polygon_point{
                    .screen = {static_cast <float>(k.screen.x), static_cast <float>(k.screen.y)},
                    .c = static_cast <float>(k.shade)};
            };
            const std::array <retro_poly::polygon_point, 3> triangle{corner(p0), corner(p1), corner(p2)};
            retro_poly::draw_gouraud_polygon(screen().pixels(), triangle);
        }
    }
    m_angles.advance(1, 2, -3);
}

} // namespace

std::unique_ptr <effect_base> make_gouraud_shaded_cube() {
    return std::make_unique <gouraud_shaded_cube>();
}

} // namespace demoscene
