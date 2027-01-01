#include "solids.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../raster/quad_filler.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Flat polygons in 3D: the letters L4A turning and wandering round an ellipse, all in one
 *        colour.
 *
 * Each frame, on a cleared screen, the letters' 28 corners are turned, moved round an ellipse with
 * the first angle (by -64·cos across and 43·sin down) and projected through an eye 200 units away;
 * the nine polygons are sorted by the mean depth of their corners and filled far to near, all in
 * DAC entry 1, a violet blue.
 *
 * Port notes: 3DL4A by Bas van Gaalen; the fill and the sort are copies of his units'. A letter
 * seen edge-on with its corners all on one row sets only the first end of that row, so the row
 * reaches to where the polygon before left its second.
 */
class filled_letters final : public screen_effect {
public:
    filled_letters();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 200·(x - 64·cos φ) / (200 - z), y' = 100 + 200·(y + 43·sin φ) / (200 - z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DL4A: the letters L4A, flat polygons turning and wandering round an ellipse.";
    }

private:
    void frame() override;


    quad_filler m_polygon = quad_filler::clipped();
    byte_angles m_angles{30, 0, 0};
};

filled_letters::filled_letters()
    : screen_effect(mode_13h, frame_start::clear) {
    screen().set_palette_color(1, dac_color(25, 20, 60));
}

void filled_letters::frame() {
    const trig_tables& tables = negated_cosine_tables();
    std::array <int, 28> screen_x{};
    std::array <int, 28> screen_y{};
    std::array <int, 28> z{};
    const neutrino::point centre = screen().centre();
    for (std::size_t n = 0; n < letters_l4a_points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(letters_l4a_points[n], m_angles, tables);
        const euler::vec3i moved{r.x() + tables.cosine[m_angles.x] / 2, r.y() + tables.sine[m_angles.x] / 3, r.z()};
        const neutrino::point s = perspective_project(moved, eye_distance);
        screen_x[n] = centre.x - s.x;
        screen_y[n] = centre.y - s.y;
        z[n] = r.z();
    }
    for (const face_depth& f : sort_faces(letters_l4a_faces, z)) {
        const auto& p = letters_l4a_faces[f.face];
        m_polygon.fill(screen().pixels(), {screen_x[p[0]], screen_x[p[1]], screen_x[p[2]], screen_x[p[3]]},
                       {screen_y[p[0]], screen_y[p[1]], screen_y[p[2]], screen_y[p[3]]}, 1);
    }
    m_angles.advance(-1, -2, 2);
}

} // namespace

std::unique_ptr <effect_base> make_filled_letters() {
    return std::make_unique <filled_letters>();
}

} // namespace demoscene
