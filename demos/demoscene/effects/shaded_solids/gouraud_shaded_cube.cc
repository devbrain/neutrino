#include "solids.hh"
#include "../../bas_3d.hh"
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
 * @brief 3D_TMAP1 by Jeroen Bouwens, on Bas van Gaalen's units: a cube of twelve triangles
 *        turning, each corner's colour its depth, blended across the triangles.
 *
 * Each frame the cube's corners are turned in reals by u_3d's rrotate, steps 1, 2 and -3 about
 * x, y and z, and projected 60 away; a corner's colour is 15 + its depth / 1.2, rounded, of a
 * ramp of blues that darkens with the depth (DAC entries 1 to 31). The triangles u_3d's
 * checkfront finds turned towards the viewer are filled with their corners' colours blended,
 * by the gallery's Gouraud fill, RETRO's, in place of u_vga's, on a screen cleared each frame.
 * The program waits for no retrace; the port draws a frame a retrace.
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
    static constexpr std::array <std::array <int, 3>, 8> points{{
        {10, 10, 10}, {-10, 10, 10}, {-10, -10, 10}, {10, -10, 10},
        {10, 10, -10}, {-10, 10, -10}, {-10, -10, -10}, {10, -10, -10}}};
    // Two triangles a face, their corners counted from 0
    static constexpr std::array <std::array <std::size_t, 3>, 12> planes{{
        {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6},
        {3, 0, 4}, {3, 4, 7}, {2, 1, 0}, {2, 0, 3}, {4, 5, 6}, {4, 6, 7}}};

    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

gouraud_shaded_cube::gouraud_shaded_cube()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 31; ++i) {
        screen().set_palette_color(i, dac_color(8 - (i >> 2), 16 - (i >> 1), 32 - i));
    }
}

void gouraud_shaded_cube::frame() {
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
    for (const auto& [p0, p1, p2] : planes) {
        if (!bas_3d::checkfront(bx[p0], by[p0], bx[p1], by[p1], bx[p2], by[p2])) {
            const auto corner = [&bx, &by, &bz](std::size_t p) {
                return retro_poly::polygon_point{.x = static_cast <float>(bx[p]), .y = static_cast <float>(by[p]),
                                                 .c = static_cast <float>(bz[p])};
            };
            const std::array <retro_poly::polygon_point, 3> triangle{corner(p0), corner(p1), corner(p2)};
            retro_poly::draw_gouraud_polygon(screen().pixels(), triangle);
        }
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 3);
}

} // namespace

std::unique_ptr <effect_base> make_gouraud_shaded_cube() {
    return std::make_unique <gouraud_shaded_cube>();
}

} // namespace demoscene
