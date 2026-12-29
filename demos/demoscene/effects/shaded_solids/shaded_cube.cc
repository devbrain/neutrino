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
 * @brief 3DCUBESH by Bas van Gaalen: 3DCUBE's cube, its three nearest faces shaded by their depth
 *        in blues.
 *
 * The program is 3DCUBE's with the faces' colours from their mean depth (colour depth + 25,
 * DAC entries 1 to 63 a ramp of blue), turning one step a frame about each axis. Its cosine is
 * its sine table read 192 entries on, modulo 255, not 256: from step 63 on a step ahead. Each
 * frame it fills the three faces of the frame before in black and never clears the screen; the
 * fill is quad_filler's unclipped one, the sort u_3d's quicksort, both copied into the program.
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
    std::vector <face_depth> m_order = std::vector <face_depth>(bas_cube_faces.size());
    quad_filler m_polygon = quad_filler::unclipped();
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

shaded_cube::shaded_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 1; i <= 63; ++i) {
        screen().set_palette_color(i, dac_color(i / 4, i / 2, i));
    }
}

void shaded_cube::fill_face(std::size_t n, std::uint8_t c) {
    const auto& p = bas_cube_faces[m_order[n].face];
    m_polygon.fill(screen().pixels(), {m_xp[p[0]], m_xp[p[1]], m_xp[p[2]], m_xp[p[3]]},
                   {m_yp[p[0]], m_yp[p[1]], m_yp[p[2]], m_yp[p[3]]}, c);
}

void shaded_cube::frame() {
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, 0);
    }
    std::array <int, 8> zp{};
    for (std::size_t n = 0; n < bas_cube_points.size(); ++n) {
        const auto& [px, py, pz] = bas_cube_points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, wrapped_cos_tables());
        const neutrino::point s = u3d_project(r, dist);
        m_xp[n] = 160 - s.x;
        m_yp[n] = 100 - s.y;
        zp[n] = r.z();
    }
    m_order = sort_faces(bas_cube_faces, zp);
    for (std::size_t n = 3; n < 6; ++n) {
        fill_face(n, static_cast <std::uint8_t>(m_order[n].depth + 25));
    }
    ++m_phix;
    ++m_phiy;
    --m_phiz;
}

} // namespace

std::unique_ptr <effect_base> make_shaded_cube() {
    return std::make_unique <shaded_cube>();
}

} // namespace demoscene
