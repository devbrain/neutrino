#include "texture_cubes.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
#include "../../assets/bas_pictures.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/screen_effect.hh"
#include "../../raster/retro_poly.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief 3D_TMAP3 by Jeroen Bouwens, on Bas van Gaalen's units: a cube of twelve triangles
 *        turning, each face a tile of GFXFX2.PCX's "GFX FX2", darker as it is farther, the
 *        tiles' corners breathing in and out.
 *
 * The texture is the picture's top left 270x180 pixels: six tiles of 89, each a colour of a run
 * of 32 shades that darkens to black. Each frame the cube's corners are turned in reals by
 * u_3d's rrotate, steps 1, 2 and 2 about x, y and z, and projected 60 away; a corner's shade is
 * 15 + its depth / 1.2, rounded. The triangles u_3d's checkfront finds turned towards the viewer
 * are filled with the texture, each pixel its texel plus the shade, as u_vga's gouraudtexture
 * colours them, by the gallery's Gouraud fill, RETRO's, in place of u_vga's, on a screen cleared
 * each frame. After each frame the texture coordinates move to 45 ± a sine of 2 to 42 within
 * each tile, its step 5 of 256 a frame. The program waits for no retrace; the port draws a frame
 * a retrace.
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
    std::array <std::array <int, 3>, 12> m_ut{};
    std::array <std::array <int, 3>, 12> m_vt{};
    std::array <std::uint8_t, 256> m_magntab{};     // the breathing's sine
    std::uint8_t m_magidx = 0;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

gouraud_texture_cube::gouraud_texture_cube()
    : screen_effect(mode_13h, frame_start::clear) {
    const indexed_picture& pcx = gfxfx2_picture();
    for (std::size_t j = 0; j < texture_height; ++j) {
        for (std::size_t i = 0; i < texture_width; ++i) {
            m_picture[texture_width * j + i] = pcx.pixels[static_cast <std::size_t>(pcx.width) * j + i];
        }
    }
    screen().set_palette(0, dac_palette(pcx.palette));
    set_uv(0, 88);
    fill_sine_table(m_magntab, {.amplitude = 20, .offset = 22, .turns = 2, .period = 255});
}

void gouraud_texture_cube::set_uv(int low, int high) {
    std::size_t k = 0;
    for (int i = 0; i <= 1; ++i) {
        for (int j = 0; j <= 2; ++j) {
            m_ut[k] = {j * 89 + low, j * 89 + high, j * 89 + high};
            m_vt[k] = {i * 89 + low, i * 89 + low, i * 89 + high};
            ++k;
            m_ut[k] = {j * 89 + low, j * 89 + high, j * 89 + low};
            m_vt[k] = {i * 89 + low, i * 89 + high, i * 89 + high};
            ++k;
        }
    }
}

void gouraud_texture_cube::frame() {
    std::array <int, 8> bx{};
    std::array <int, 8> by{};
    std::array <int, 8> bz{};
    for (std::size_t i = 0; i < bas_tmap_cube_points.size(); ++i) {
        const auto& [px, py, pz] = bas_tmap_cube_points[i];
        const euler::vec3d r = u3d_rotate_real({double(px), double(py), double(pz)}, {m_phix, m_phiy, m_phiz});
        const double xt = r.x();
        const double yt = r.y();
        double zt = r.z();
        // Pascal's round: halves away from 0
        bz[i] = 15 + static_cast <int>(std::lround(zt / 1.2));
        zt = zt + 60;
        bx[i] = 160 + static_cast <int>(std::lround((xt * depth) / zt));
        by[i] = 100 + static_cast <int>(std::lround((yt * depth * 0.8333) / zt));
    }
    for (std::size_t i = 0; i < bas_tmap_cube_faces.size(); ++i) {
        const auto& [p0, p1, p2] = bas_tmap_cube_faces[i];
        if (u3d_faces_front({bx[p0], by[p0]}, {bx[p1], by[p1]}, {bx[p2], by[p2]})) {
            const auto corner = [&](std::size_t p, std::size_t n) {
                return retro_poly::polygon_point{.x = static_cast <float>(bx[p]), .y = static_cast <float>(by[p]),
                                                 .c = static_cast <float>(bz[p]),
                                                 .u = static_cast <float>(m_ut[i][n]),
                                                 .v = static_cast <float>(m_vt[i][n])};
            };
            const std::array <retro_poly::polygon_point, 3> triangle{corner(p0, 0), corner(p1, 1), corner(p2, 2)};
            retro_poly::draw_gouraud_texture_polygon(screen().pixels(), triangle, m_picture, texture_width);
        }
    }
    m_magidx = static_cast <std::uint8_t>(m_magidx + 5);
    set_uv(45 - m_magntab[m_magidx], 45 + m_magntab[m_magidx]);
    m_phix = static_cast <std::uint8_t>(m_phix + 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz + 2);
}

} // namespace

std::unique_ptr <effect_base> make_gouraud_texture_cube() {
    return std::make_unique <gouraud_texture_cube>();
}

} // namespace demoscene
