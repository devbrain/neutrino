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

namespace demoscene {

namespace {

/**
 * @brief 3DL4A by Bas van Gaalen: the letters L4A, flat polygons in one colour, turning in 3D and
 *        wandering round an ellipse.
 *
 * Each frame the program turns the letters' 28 corners, moves them round an ellipse with the first
 * angle (by -64·cos across and 43·sin down), projects them through an eye 200 units away, sorts the
 * nine polygons by the mean depth of their corners and fills them far to near, all in DAC entry 1,
 * a violet blue. The program draws in the VGA's unchained mode on two pages of 320x200, clearing
 * each before it draws, and waits for the retrace: one frame a retrace, as here. Its fill is
 * quad_filler's clipped one, the sort u_3d's quicksort, both copied into the program. A letter seen
 * edge-on with its corners all on one row sets only the first end of that row, so the row reaches
 * to where the polygon before left its second.
 */
class polygoned_l4a final : public screen_effect {
public:
    polygoned_l4a();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 200·(x - 64·cos φ) / (200 - z), y' = 100 + 200·(y + 43·sin φ) / (200 - z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DL4A: the letters L4A, flat polygons turning and wandering round an ellipse.";
    }

private:
    void frame() override;

    static constexpr int dist = 200;

    quad_filler m_polygon = quad_filler::clipped();
    std::uint8_t m_phix = 30;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
};

polygoned_l4a::polygoned_l4a()
    : screen_effect(mode_13h, frame_start::clear) {
    screen().set_palette_color(1, dac_color(25, 20, 60));
}

void polygoned_l4a::frame() {
    const u3d_tables& tables = threedee_tables();
    std::array <int, 28> xp{};
    std::array <int, 28> yp{};
    std::array <int, 28> z{};
    for (std::size_t n = 0; n < bas_l4a_points.size(); ++n) {
        const auto& [px, py, pz] = bas_l4a_points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, tables);
        const euler::vec3i moved{r.x() + tables.cosine[m_phix] / 2, r.y() + tables.sine[m_phix] / 3, r.z()};
        const neutrino::point s = u3d_project(moved, dist);
        xp[n] = 160 - s.x;
        yp[n] = 100 - s.y;
        z[n] = r.z();
    }
    for (const face_depth& f : sort_faces(bas_l4a_faces, z)) {
        const auto& p = bas_l4a_faces[f.face];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, 1);
    }
    m_phix = static_cast <std::uint8_t>(m_phix - 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy - 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz + 2);
}

} // namespace

std::unique_ptr <effect_base> make_polygoned_l4a() {
    return std::make_unique <polygoned_l4a>();
}

} // namespace demoscene
