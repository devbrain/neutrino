#include "texture_cubes.hh"
#include "../../bas_3d.hh"
#include "../../bas_pictures.hh"
#include "../../screen/screen_effect.hh"
#include "../../retro_poly.hh"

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
    static constexpr std::array <std::array <int, 3>, 8> points{{
        {10, 10, 10}, {-10, 10, 10}, {-10, -10, 10}, {10, -10, 10},
        {10, 10, -10}, {-10, 10, -10}, {-10, -10, -10}, {10, -10, -10}}};
    // Two triangles a face, their corners counted from 0
    static constexpr std::array <std::array <std::size_t, 3>, 12> planes{{
        {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6},
        {3, 0, 4}, {3, 4, 7}, {2, 1, 0}, {2, 0, 3}, {4, 5, 6}, {4, 6, 7}}};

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
    for (std::size_t i = 0; i < pcx.palette.size(); ++i) {
        const auto c = pcx.palette[i];
        screen().set_palette_color(static_cast <int>(i), dac_color(c.r >> 2, c.g >> 2, c.b >> 2));
    }
    set_uv(0, 88);
    for (std::size_t i = 0; i < m_magntab.size(); ++i) {
        // Pascal's round: halves away from 0
        const double s = std::sin(static_cast <double>(i) * 4 * std::numbers::pi / 255);
        m_magntab[i] = static_cast <std::uint8_t>(std::lround(s * 20) + 22);
    }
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
    for (std::size_t i = 0; i < points.size(); ++i) {
        double xt = points[i][0];
        double yt = points[i][1];
        double zt = points[i][2];
        bas_3d::rrotate(xt, yt, zt, m_phix, m_phiy, m_phiz);
        // Pascal's round: halves away from 0
        bz[i] = 15 + static_cast <int>(std::lround(zt / 1.2));
        zt = zt + 60;
        bx[i] = 160 + static_cast <int>(std::lround((xt * depth) / zt));
        by[i] = 100 + static_cast <int>(std::lround((yt * depth * 0.8333) / zt));
    }
    for (std::size_t i = 0; i < planes.size(); ++i) {
        const auto& [p0, p1, p2] = planes[i];
        if (!bas_3d::checkfront(bx[p0], by[p0], bx[p1], by[p1], bx[p2], by[p2])) {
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
