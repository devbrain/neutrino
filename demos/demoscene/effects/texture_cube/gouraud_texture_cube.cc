#include "texture_cubes.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/sine_table.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../raster/draw_picture.hh"
#include "../../raster/polygon_fills.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A turning cube of texture-mapped tiles, darker as they are farther, each tile zooming in
 *        and out.
 *
 * The texture is a picture's top left 270x180 pixels: six tiles of 89, each in a colour whose 32
 * palette entries darken to black. A frame turns the cube's eight corners, steps 1, 2 and 2 of 255
 * a turn about x, y and z, and projects them 60 away; a corner's shade is 15 + its depth / 1.2,
 * rounded. Each triangle that faces the viewer is filled with its corners' shades and texture
 * coordinates blended across it, a pixel's colour its texel plus its shade, so the farther a part
 * of the cube, the further down its colour's run toward black. After each frame every face's
 * texture coordinates are set to the square of its tile from 45 - m to 45 + m, m = 22 + 20·sin
 * moving 5 of 256 steps a frame, so the tiles zoom in and out.
 *
 * Port notes: 3D_TMAP3 by Jeroen Bouwens, on Bas van Gaalen's units; the picture is GFXFX2.PCX's
 * "GFX FX2". Its triangles are filled by RETRO's Gouraud texture fill in place of u_vga's
 * gouraudtexture, which coloured them the same way.
 */
class gouraud_texture_cube final : public screen_effect {
public:
    gouraud_texture_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel = texel(u, v) + 15 + round(z / 1.2), u and v within a tile at 45 ± (round(20·sin) + 22)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D_TMAP3: a cube turning, its faces the tiles of GFX FX2, darker as they are farther, their "
               "corners breathing in and out.";
    }

private:
    void frame() override;
    /// The texture coordinates of every triangle's corners, each tile from @p low to @p high.
    void set_uv(int low, int high);

    static constexpr int depth = 300;
    static constexpr int texture_width = 270;
    static constexpr int texture_height = 180;

    std::array <std::uint8_t, texture_width * texture_height> m_picture{};
    std::array <std::array <int, 3>, 12> m_corner_u{};
    std::array <std::array <int, 3>, 12> m_corner_v{};
    std::array <std::uint8_t, 256> m_zoom_sine{};     // the breathing's sine
    std::uint8_t m_zoom_phase = 0;
    byte_angles m_angles{};
};

gouraud_texture_cube::gouraud_texture_cube()
    : screen_effect(mode_13h, frame_start::clear) {
    const picture& pcx = gfx_fx2_tiles();
    draw_picture(m_picture, texture_width, 0, 0, pcx);      // its top left, the rest cut off
    screen().set_palette(0, to_dac_colors(pcx.palette));
    set_uv(0, 88);
    fill_sine_table(m_zoom_sine, {.amplitude = 20, .offset = 22, .turns = 2, .period = 255});
}

void gouraud_texture_cube::set_uv(int low, int high) {
    std::size_t k = 0;
    for (int i = 0; i <= 1; ++i) {
        for (int j = 0; j <= 2; ++j) {
            m_corner_u[k] = {j * 89 + low, j * 89 + high, j * 89 + high};
            m_corner_v[k] = {i * 89 + low, i * 89 + low, i * 89 + high};
            ++k;
            m_corner_u[k] = {j * 89 + low, j * 89 + high, j * 89 + low};
            m_corner_v[k] = {i * 89 + low, i * 89 + high, i * 89 + high};
            ++k;
        }
    }
}

void gouraud_texture_cube::frame() {
    const neutrino::point centre = screen().centre();
    std::array <shaded_corner, 8> corners{};
    for (std::size_t i = 0; i < triangulated_cube_20_points.size(); ++i) {
        const mesh_point& p = triangulated_cube_20_points[i];
        const euler::vec3d r = rotate_in_reals({double(p.x()), double(p.y()), double(p.z())}, m_angles);
        corners[i] = project_shaded_corner(r, depth, centre);
    }
    for (std::size_t i = 0; i < triangulated_cube_20_faces.size(); ++i) {
        const auto& [p0, p1, p2] = triangulated_cube_20_faces[i];
        if (faces_front(corners[p0].screen, corners[p1].screen, corners[p2].screen)) {
            const auto corner = [&](std::size_t p, std::size_t n) {
                const shaded_corner& k = corners[p];
                return polygon_fills::polygon_point{
                    .screen = {static_cast <float>(k.screen.x), static_cast <float>(k.screen.y)},
                    .color = static_cast <float>(k.shade),
                    .uv = {static_cast <float>(m_corner_u[i][n]), static_cast <float>(m_corner_v[i][n])}};
            };
            const std::array <polygon_fills::polygon_point, 3> triangle{corner(p0, 0), corner(p1, 1), corner(p2, 2)};
            polygon_fills::draw_gouraud_textured_polygon(screen().pixels(), triangle, m_picture, texture_width);
        }
    }
    m_zoom_phase = static_cast <std::uint8_t>(m_zoom_phase + 5);
    set_uv(45 - m_zoom_sine[m_zoom_phase], 45 + m_zoom_sine[m_zoom_phase]);
    m_angles.advance(1, 2, 2);
}

} // namespace

std::unique_ptr <effect_base> make_gouraud_texture_cube() {
    return std::make_unique <gouraud_texture_cube>();
}

} // namespace demoscene
