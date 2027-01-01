#include "solids.hh"
#include "object_mesh.hh"
#include "../../gallery/keys.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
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
// numbers the corners from 1; here they count from 0. Its cube is cube_60 (geometry/meshes.hh)
// with the corners in another order and every face going round the same way, as its test of
// the faces that look at the eye needs; cube_60's solids draw far to near and need no order.
constexpr std::array <mesh_point, 8> program_cube_points{{
    {-30, -30, 30}, {30, -30, 30}, {30, 30, 30}, {-30, 30, 30}, {-30, -30, -30}, {30, -30, -30}, {30, 30, -30},
    {-30, 30, -30}}};
constexpr std::array <std::array <std::size_t, 4>, 6> program_cube_faces{{
    {0, 1, 2, 3}, {1, 5, 6, 2}, {5, 4, 7, 6}, {4, 0, 3, 7}, {4, 5, 1, 0}, {3, 2, 6, 7}}};
constexpr std::array <mesh_point, 12> ten_faced_solid_points{{
    {-20, -30, 20}, {20, -30, 20}, {40, 0, 40}, {-40, 0, 40}, {20, 30, 20}, {-20, 30, 20}, {-20, -30, -20},
    {20, -30, -20}, {40, 0, -40}, {-40, 0, -40}, {20, 30, -20}, {-20, 30, -20}}};
constexpr std::array <std::array <std::size_t, 4>, 10> ten_faced_solid_faces{{
    {0, 1, 2, 3}, {3, 2, 4, 5}, {1, 7, 8, 2}, {2, 8, 10, 4}, {7, 6, 9, 8}, {8, 9, 11, 10}, {6, 0, 3, 9},
    {9, 3, 5, 11}, {6, 7, 1, 0}, {5, 4, 10, 11}}};

constexpr std::size_t most_points = 12;

constexpr std::array <object_mesh, 2> objects{{
    {{program_cube_points, program_cube_faces}, "3D_LINE, cube: a cube's edges, the faces turned away left out."},
    {{ten_faced_solid_points, ten_faced_solid_faces},
     "3D_LINE, deca: a ten-faced solid's edges, the faces turned away left out."}}};

static_assert(std::ranges::all_of(objects, [](const object_mesh& o) {
    return o.mesh.points.size() <= most_points;
}));

/**
 * @brief Hidden lines: an object's edges turning in 3D, the faces turned away from the eye left
 *        out.
 *
 * Each frame, on a cleared screen, the object's corners are turned by sine tables and projected
 * into the middle of the screen, and the faces sorted by the mean depth of their corners. A face
 * looks at the eye when its first three corners go round the right way on the screen, the cross
 * product of two of its edges not above 0; those faces have their four edges drawn in DAC entry
 * 200, a blue-grey.
 *
 * Port notes: 3D_LINE by Bas van Gaalen, on his u_3d and u_vga units. The program is built with
 * one object; here M moves to the next, the angles going on.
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
    byte_angles m_angles{0, 128, 0};
};

hidden_lines::hidden_lines()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 255; ++i) {
        screen().set_palette_color(i, dac_color(i / 16, i / 8, i / 4));
    }
}

void hidden_lines::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_object = cycle(m_object, objects.size());
    }
}

void hidden_lines::frame() {
    const object_mesh& object = objects[m_object];
    std::array <int, most_points> screen_x{};
    std::array <int, most_points> screen_y{};
    std::array <int, most_points> z{};
    for (std::size_t n = 0; n < object.mesh.points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(object.mesh.points[n], m_angles, negated_trig_tables());
        const neutrino::point s = perspective_project(r, eye_distance, screen().centre());
        screen_x[n] = s.x;
        screen_y[n] = s.y;
        z[n] = r.z();
    }
    const auto pixels = screen().pixels();
    for (const face_depth& f : sort_faces(object.mesh.faces, z)) {
        const auto& p = object.mesh.faces[f.face];
        if (faces_front({screen_x[p[0]], screen_y[p[0]]}, {screen_x[p[1]], screen_y[p[1]]},
                        {screen_x[p[2]], screen_y[p[2]]})) {
            for (std::size_t e = 0; e < 4; ++e) {
                const std::size_t from = p[e];
                const std::size_t to = p[(e + 1) % 4];
                for (const std::uint16_t at :
                     wrapped_line_offsets({screen_x[from], screen_y[from]}, {screen_x[to], screen_y[to]})) {
                    if (at < pixels.size()) {
                        pixels[at] = 200;
                    }
                }
            }
        }
    }
    m_angles.advance(1, 1, -2);
}

} // namespace

std::unique_ptr <effect_base> make_hidden_lines() {
    return std::make_unique <hidden_lines>();
}

} // namespace demoscene
