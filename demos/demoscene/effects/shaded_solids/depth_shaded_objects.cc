#include "solids.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../raster/quad_filler.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

// The program's nine objects, one chosen by a $define when it is built. It numbers the corners
// from 1; here they count from 0.
constexpr std::array <mesh_point, 38> letters_loes_points{{
    {-70, -25, -15}, {-40, -25, -15}, {-40, -15, -15}, {-60, -15, -15}, {-60, 25, -15}, {-70, 25, -15},
    {-35, -25, -5}, {-5, -25, -5}, {-5, 25, -5}, {-35, 25, -5}, {-25, -15, -5}, {-15, -15, -5}, {-15, 15, -5},
    {-25, 15, -5}, {0, -25, 5}, {30, -25, 5}, {30, -15, 5}, {10, -15, 5}, {8, -5, 5}, {20, -5, 5}, {20, 5, 5},
    {8, 5, 5}, {10, 15, 5}, {30, 15, 5}, {30, 25, 5}, {0, 25, 5}, {35, -25, 15}, {65, -25, 15}, {65, 5, 15},
    {45, 5, 15}, {45, 15, 15}, {65, 15, 15}, {65, 25, 15}, {35, 25, 15}, {35, -5, 15}, {55, -5, 15},
    {55, -15, 15}, {35, -15, 15}}};
constexpr std::array <std::array <std::size_t, 4>, 15> letters_loes_faces{{
    {0, 1, 2, 3}, {0, 3, 4, 5}, {6, 7, 11, 10}, {7, 8, 12, 11}, {13, 12, 8, 9}, {6, 10, 13, 9},
    {14, 15, 16, 17}, {14, 17, 22, 25}, {18, 19, 20, 21}, {22, 23, 24, 25}, {26, 27, 36, 37}, {27, 28, 35, 36},
    {34, 35, 28, 29}, {34, 29, 30, 33}, {30, 31, 32, 33}}};
constexpr std::array <mesh_point, 8> bar_points{{
    {-20, -40, 20}, {20, -40, 20}, {20, -40, -20}, {-20, -40, -20}, {-20, 40, 20}, {20, 40, 20}, {20, 40, -20},
    {-20, 40, -20}}};
constexpr std::array <mesh_point, 8> truncated_pyramid_points{{
    {-40, -40, -20}, {-10, -10, 20}, {10, -10, 20}, {40, -40, -20}, {-40, 40, -20}, {-10, 10, 20}, {10, 10, 20},
    {40, 40, -20}}};
constexpr std::array <mesh_point, 40> letters_bas_points{{
    {-55, -25, 0}, {-30, -25, 0}, {-25, -20, 0}, {-25, -5, 0}, {-30, 0, 0}, {-25, 5, 0}, {-25, 20, 0},
    {-30, 25, 0}, {-55, 25, 0}, {-45, -15, 0}, {-35, -15, 0}, {-35, -5, 0}, {-47, -5, 0}, {-47, 5, 0},
    {-35, 5, 0}, {-35, 15, 0}, {-45, 15, 0}, {-15, -25, 0}, {-5, -25, 0}, {-5, -15, 0}, {5, -15, 0},
    {5, -25, 0}, {15, -25, 0}, {5, 25, 0}, {-5, 25, 0}, {-5, -5, 0}, {5, -5, 0}, {0, 15, 0}, {25, -25, 0},
    {55, -25, 0}, {55, 5, 0}, {35, 5, 0}, {35, 15, 0}, {55, 15, 0}, {55, 25, 0}, {25, 25, 0}, {25, -5, 0},
    {45, -5, 0}, {45, -15, 0}, {25, -15, 0}}};
constexpr std::array <std::array <std::size_t, 4>, 16> letters_bas_faces{{
    {0, 1, 10, 9}, {1, 2, 3, 10}, {3, 4, 11, 10}, {11, 5, 6, 14}, {14, 6, 7, 15}, {15, 7, 8, 16}, {0, 9, 16, 8},
    {12, 11, 14, 13}, {17, 18, 23, 24}, {21, 22, 23, 27}, {19, 20, 26, 25}, {28, 29, 38, 39}, {29, 30, 37, 38},
    {30, 31, 36, 37}, {31, 32, 35, 36}, {32, 33, 34, 35}}};
constexpr std::array <mesh_point, 36> chequerboard_points{{
    {-50, -50, 20}, {-30, -50, 20}, {-10, -50, 20}, {10, -50, 20}, {30, -50, 20}, {50, -50, 20}, {-50, -30, 20},
    {-30, -30, 20}, {-10, -30, 20}, {10, -30, 20}, {30, -30, 20}, {50, -30, 20}, {-50, -10, 20}, {-30, -10, 20},
    {-10, -10, 20}, {10, -10, 20}, {30, -10, 20}, {50, -10, 20}, {-50, 10, 20}, {-30, 10, 20}, {-10, 10, 20},
    {10, 10, 20}, {30, 10, 20}, {50, 10, 20}, {-50, 30, 20}, {-30, 30, 20}, {-10, 30, 20}, {10, 30, 20},
    {30, 30, 20}, {50, 30, 20}, {-50, 50, 20}, {-30, 50, 20}, {-10, 50, 20}, {10, 50, 20}, {30, 50, 20},
    {50, 50, 20}}};
constexpr std::array <std::array <std::size_t, 4>, 13> chequerboard_faces{{
    {0, 1, 7, 6}, {2, 3, 9, 8}, {4, 5, 11, 10}, {7, 8, 14, 13}, {9, 10, 16, 15}, {12, 13, 19, 18},
    {14, 15, 21, 20}, {16, 17, 23, 22}, {19, 20, 26, 25}, {21, 22, 28, 27}, {24, 25, 31, 30}, {26, 27, 33, 32},
    {28, 29, 35, 34}}};
constexpr std::array <mesh_point, 41> letters_sven_points{{
    {-75, -25, 0}, {-45, -25, 0}, {-45, 5, 0}, {-65, 5, 0}, {-65, 15, 0}, {-45, 15, 0}, {-45, 25, 0},
    {-75, 25, 0}, {-75, -5, 0}, {-55, -5, 0}, {-55, -15, 0}, {-75, -15, 0}, {-25, -25, 0}, {-15, -25, 0},
    {-5, 25, 0}, {-15, 25, 0}, {-20, -15, 0}, {-25, 25, 0}, {-35, 25, 0}, {5, -25, 0}, {35, -25, 0},
    {35, -15, 0}, {15, -15, 0}, {15, -5, 0}, {25, -5, 0}, {25, 5, 0}, {15, 5, 0}, {15, 15, 0}, {35, 15, 0},
    {35, 25, 0}, {5, 25, 0}, {45, -25, 0}, {55, -25, 0}, {55, 15, 0}, {65, -25, 0}, {75, -25, 0}, {75, 25, 0},
    {65, 25, 0}, {65, -15, 0}, {55, 25, 0}, {45, 25, 0}}};
constexpr std::array <std::array <std::size_t, 4>, 14> letters_sven_faces{{
    {0, 1, 10, 11}, {1, 2, 9, 10}, {2, 3, 8, 9}, {3, 4, 7, 8}, {4, 5, 6, 7}, {12, 13, 17, 18}, {13, 14, 15, 16},
    {19, 20, 21, 22}, {22, 27, 30, 19}, {23, 24, 25, 26}, {27, 28, 29, 30}, {31, 32, 39, 40}, {33, 34, 38, 39},
    {34, 35, 36, 37}}};

/// One of the program's objects.
struct object_mesh {
    quad_mesh mesh;
    std::size_t first_drawn;                ///< the first face drawn, counted from the farthest
    std::string_view description;
};

constexpr std::size_t most_points = 41;

constexpr std::array <object_mesh, 9> objects{{
    {hexagon_ring, 0, "3D_13H, deca: a hexagonal solid open on two sides, its faces filled far to near."},
    {cube_60, 3, "3D_13H, cube: a cube, its three nearest faces filled."},
    {letters_l4a, 0, "3D_13H, l4a: the letters L4A, flat polygons."},
    {{letters_loes_points, letters_loes_faces}, 0, "3D_13H, loes: the letters LOES, each at its own depth."},
    {{bar_points, cube_faces}, 2, "3D_13H, bar: a bar, its four nearest faces filled."},
    {{truncated_pyramid_points, cube_faces}, 1, "3D_13H, tri: a truncated pyramid, its five nearest faces filled."},
    {{letters_bas_points, letters_bas_faces}, 0, "3D_13H, bas: the letters BAS, flat polygons."},
    {{chequerboard_points, chequerboard_faces}, 0, "3D_13H, check: a chequerboard of thirteen squares."},
    {{letters_sven_points, letters_sven_faces}, 0, "3D_13H, sven: the letters SVEN, flat polygons."}}};

static_assert(std::ranges::all_of(objects, [](const object_mesh& o) {
    return o.mesh.points.size() <= most_points && o.first_drawn < o.mesh.faces.size();
}));

/**
 * @brief Depth-shaded polygons: one of nine objects of flat faces turning and wandering round an
 *        ellipse, each face in a blue-grey as light as the face is near.
 *
 * Each frame, on a cleared screen, the object's corners are turned by sine tables and projected
 * through an eye 200 units away, and the faces sorted by the mean depth of their corners and
 * filled far to near in colour depth + 130 (DAC entries 1 to 255, a ramp of blue-grey), from the
 * object's first face drawn on: the solids show only their nearest. The polygons are moved by
 * (-64·cos, -32·sin) of the first two angles, the tables being negated.
 *
 * Port notes: 3D_13H by Bas van Gaalen, on his u_3d and u_vga units. The program is built with one
 * object; here M moves to the next, the angles going on.
 */
class depth_shaded_objects final : public screen_effect {
public:
    depth_shaded_objects();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 - 64·cos φx + 200·x / (z - 200), y' = 100 - 32·sin φy + 200·y / (z - 200)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return objects[m_object].description;
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    std::size_t m_object = 0;
    quad_filler m_polygon = quad_filler::inset_by_one();
    byte_angles m_angles{0, 128, 0};
};

depth_shaded_objects::depth_shaded_objects()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 255; ++i) {
        screen().set_palette_color(i, dac_color(i / 16, i / 8, i / 4));
    }
}

void depth_shaded_objects::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_object = (m_object + 1) % objects.size();
    }
}

void depth_shaded_objects::frame() {
    const object_mesh& object = objects[m_object];
    std::array <int, most_points> screen_x{};
    std::array <int, most_points> screen_y{};
    std::array <int, most_points> z{};
    const trig_tables& tables = negated_trig_tables();
    for (std::size_t n = 0; n < object.mesh.points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(object.mesh.points[n], m_angles, tables);
        const neutrino::point s = perspective_project(r);
        screen_x[n] = s.x;
        screen_y[n] = s.y;
        z[n] = r.z();
    }
    const std::vector <face_depth> order = sort_faces(object.mesh.faces, z);
    const neutrino::point centre = screen().centre();
    const int offset_x = centre.x + tables.cosine[m_angles.x] / 2;
    const int offset_y = centre.y + tables.sine[m_angles.y] / 4;
    for (std::size_t n = object.first_drawn; n < order.size(); ++n) {
        const auto& p = object.mesh.faces[order[n].face];
        m_polygon.fill(screen().pixels(),
                       {screen_x[p[0]] + offset_x, screen_x[p[1]] + offset_x, screen_x[p[2]] + offset_x,
                        screen_x[p[3]] + offset_x},
                       {screen_y[p[0]] + offset_y, screen_y[p[1]] + offset_y, screen_y[p[2]] + offset_y,
                        screen_y[p[3]] + offset_y},
                       static_cast <std::uint8_t>(order[n].depth + 130));
    }
    m_angles.advance(2, 2, -3);
}

} // namespace

std::unique_ptr <effect_base> make_depth_shaded_objects() {
    return std::make_unique <depth_shaded_objects>();
}

} // namespace demoscene
