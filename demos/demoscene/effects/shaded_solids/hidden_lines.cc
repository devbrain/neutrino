#include "solids.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
#include "../../raster/lines.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

// The program's two objects, one chosen by a $define when it is built, the cube by default. It
// numbers the corners from 1; here they count from 0.
constexpr std::array <std::array <int, 3>, 8> cube_points{{
    {-30, -30, 30}, {30, -30, 30}, {30, 30, 30}, {-30, 30, 30}, {-30, -30, -30}, {30, -30, -30}, {30, 30, -30},
    {-30, 30, -30}}};
constexpr std::array <std::array <std::size_t, 4>, 6> cube_planes{{
    {0, 1, 2, 3}, {1, 5, 6, 2}, {5, 4, 7, 6}, {4, 0, 3, 7}, {4, 5, 1, 0}, {3, 2, 6, 7}}};
constexpr std::array <std::array <int, 3>, 12> deca_points{{
    {-20, -30, 20}, {20, -30, 20}, {40, 0, 40}, {-40, 0, 40}, {20, 30, 20}, {-20, 30, 20}, {-20, -30, -20},
    {20, -30, -20}, {40, 0, -40}, {-40, 0, -40}, {20, 30, -20}, {-20, 30, -20}}};
constexpr std::array <std::array <std::size_t, 4>, 10> deca_planes{{
    {0, 1, 2, 3}, {3, 2, 4, 5}, {1, 7, 8, 2}, {2, 8, 10, 4}, {7, 6, 9, 8}, {8, 9, 11, 10}, {6, 0, 3, 9},
    {9, 3, 5, 11}, {6, 7, 1, 0}, {5, 4, 10, 11}}};

/// One of the program's objects.
struct object_mesh {
    quad_mesh mesh;
    std::string_view description;
};

constexpr std::size_t most_points = 12;

constexpr std::array <object_mesh, 2> objects{{
    {{cube_points, cube_planes}, "3D_LINE, cube: a cube's edges, the faces turned away left out."},
    {{deca_points, deca_planes}, "3D_LINE, deca: a ten-faced solid's edges, the faces turned away left out."}}};

static_assert(std::ranges::all_of(objects, [](const object_mesh& o) {
    return o.mesh.points.size() <= most_points;
}));

/**
 * @brief 3D_LINE by Bas van Gaalen: hidden lines, an object's edges turning in 3D, the faces turned
 *        away from the eye left out, on his u_3d and u_vga units.
 *
 * Each frame the program turns the object's corners by u_3d's rotate, projects them by its
 * conv3dto2d into the middle of the screen, sorts the faces by the mean depth of their corners
 * with its quicksort, clears its screen and draws each face's four edges with u_vga's vga_line in
 * DAC entry 200, a blue-grey, where u_3d's checkfront says the face looks at the eye. The
 * program is built with one object; here M moves to the next, the angles going on. A line drawn
 * with x falling leaves the CPU's direction flag set, so that the unit's cls and flip then run
 * backwards and leave bytes 2 to 1537 of the screen as they were; the objects never reach those
 * rows, and that is not done here.
 */
class hidden_lines final : public screen_effect {
public:
    hidden_lines();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face drawn where (x3 - x1)·(y2 - y1) - (x2 - x1)·(y3 - y1) <= 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return objects[m_object].description;
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_object = 0;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 128;
    std::uint8_t m_phiz = 0;
};

hidden_lines::hidden_lines()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 255; ++i) {
        screen().set_palette_color(i, dac_color(i / 16, i / 8, i / 4));
    }
}

void hidden_lines::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_object = (m_object + 1) % objects.size();
    }
}

void hidden_lines::frame() {
    const object_mesh& object = objects[m_object];
    std::array <int, most_points> xp{};
    std::array <int, most_points> yp{};
    std::array <int, most_points> z{};
    for (std::size_t n = 0; n < object.mesh.points.size(); ++n) {
        const auto& [px, py, pz] = object.mesh.points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, u3d_unit_tables());
        const neutrino::point s = u3d_project(r, u3d_eye_distance, {160, 100});
        xp[n] = s.x;
        yp[n] = s.y;
        z[n] = r.z();
    }
    const auto pixels = screen().pixels();
    for (const face_depth& f : sort_faces(object.mesh.faces, z)) {
        const auto& p = object.mesh.faces[f.face];
        if (u3d_faces_front({xp[p[0]], yp[p[0]]}, {xp[p[1]], yp[p[1]]}, {xp[p[2]], yp[p[2]]})) {
            for (std::size_t e = 0; e < 4; ++e) {
                const std::size_t from = p[e];
                const std::size_t to = p[(e + 1) % 4];
                for (const std::uint16_t at : wrapped_line_offsets({xp[from], yp[from]}, {xp[to], yp[to]})) {
                    if (at < pixels.size()) {
                        pixels[at] = 200;
                    }
                }
            }
        }
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 1);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 1);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 2);
}

} // namespace

std::unique_ptr <effect_base> make_hidden_lines() {
    return std::make_unique <hidden_lines>();
}

} // namespace demoscene
