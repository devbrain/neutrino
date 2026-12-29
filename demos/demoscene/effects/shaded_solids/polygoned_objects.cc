#include "solids.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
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
constexpr std::array <std::array <int, 3>, 38> loes_points{{
    {-70, -25, -15}, {-40, -25, -15}, {-40, -15, -15}, {-60, -15, -15}, {-60, 25, -15}, {-70, 25, -15},
    {-35, -25, -5}, {-5, -25, -5}, {-5, 25, -5}, {-35, 25, -5}, {-25, -15, -5}, {-15, -15, -5}, {-15, 15, -5},
    {-25, 15, -5}, {0, -25, 5}, {30, -25, 5}, {30, -15, 5}, {10, -15, 5}, {8, -5, 5}, {20, -5, 5}, {20, 5, 5},
    {8, 5, 5}, {10, 15, 5}, {30, 15, 5}, {30, 25, 5}, {0, 25, 5}, {35, -25, 15}, {65, -25, 15}, {65, 5, 15},
    {45, 5, 15}, {45, 15, 15}, {65, 15, 15}, {65, 25, 15}, {35, 25, 15}, {35, -5, 15}, {55, -5, 15},
    {55, -15, 15}, {35, -15, 15}}};
constexpr std::array <std::array <std::size_t, 4>, 15> loes_planes{{
    {0, 1, 2, 3}, {0, 3, 4, 5}, {6, 7, 11, 10}, {7, 8, 12, 11}, {13, 12, 8, 9}, {6, 10, 13, 9},
    {14, 15, 16, 17}, {14, 17, 22, 25}, {18, 19, 20, 21}, {22, 23, 24, 25}, {26, 27, 36, 37}, {27, 28, 35, 36},
    {34, 35, 28, 29}, {34, 29, 30, 33}, {30, 31, 32, 33}}};
constexpr std::array <std::array <int, 3>, 8> bar_points{{
    {-20, -40, 20}, {20, -40, 20}, {20, -40, -20}, {-20, -40, -20}, {-20, 40, 20}, {20, 40, 20}, {20, 40, -20},
    {-20, 40, -20}}};
constexpr std::array <std::array <int, 3>, 8> tri_points{{
    {-40, -40, -20}, {-10, -10, 20}, {10, -10, 20}, {40, -40, -20}, {-40, 40, -20}, {-10, 10, 20}, {10, 10, 20},
    {40, 40, -20}}};
constexpr std::array <std::array <int, 3>, 40> bas_points{{
    {-55, -25, 0}, {-30, -25, 0}, {-25, -20, 0}, {-25, -5, 0}, {-30, 0, 0}, {-25, 5, 0}, {-25, 20, 0},
    {-30, 25, 0}, {-55, 25, 0}, {-45, -15, 0}, {-35, -15, 0}, {-35, -5, 0}, {-47, -5, 0}, {-47, 5, 0},
    {-35, 5, 0}, {-35, 15, 0}, {-45, 15, 0}, {-15, -25, 0}, {-5, -25, 0}, {-5, -15, 0}, {5, -15, 0},
    {5, -25, 0}, {15, -25, 0}, {5, 25, 0}, {-5, 25, 0}, {-5, -5, 0}, {5, -5, 0}, {0, 15, 0}, {25, -25, 0},
    {55, -25, 0}, {55, 5, 0}, {35, 5, 0}, {35, 15, 0}, {55, 15, 0}, {55, 25, 0}, {25, 25, 0}, {25, -5, 0},
    {45, -5, 0}, {45, -15, 0}, {25, -15, 0}}};
constexpr std::array <std::array <std::size_t, 4>, 16> bas_planes{{
    {0, 1, 10, 9}, {1, 2, 3, 10}, {3, 4, 11, 10}, {11, 5, 6, 14}, {14, 6, 7, 15}, {15, 7, 8, 16}, {0, 9, 16, 8},
    {12, 11, 14, 13}, {17, 18, 23, 24}, {21, 22, 23, 27}, {19, 20, 26, 25}, {28, 29, 38, 39}, {29, 30, 37, 38},
    {30, 31, 36, 37}, {31, 32, 35, 36}, {32, 33, 34, 35}}};
constexpr std::array <std::array <int, 3>, 36> check_points{{
    {-50, -50, 20}, {-30, -50, 20}, {-10, -50, 20}, {10, -50, 20}, {30, -50, 20}, {50, -50, 20}, {-50, -30, 20},
    {-30, -30, 20}, {-10, -30, 20}, {10, -30, 20}, {30, -30, 20}, {50, -30, 20}, {-50, -10, 20}, {-30, -10, 20},
    {-10, -10, 20}, {10, -10, 20}, {30, -10, 20}, {50, -10, 20}, {-50, 10, 20}, {-30, 10, 20}, {-10, 10, 20},
    {10, 10, 20}, {30, 10, 20}, {50, 10, 20}, {-50, 30, 20}, {-30, 30, 20}, {-10, 30, 20}, {10, 30, 20},
    {30, 30, 20}, {50, 30, 20}, {-50, 50, 20}, {-30, 50, 20}, {-10, 50, 20}, {10, 50, 20}, {30, 50, 20},
    {50, 50, 20}}};
constexpr std::array <std::array <std::size_t, 4>, 13> check_planes{{
    {0, 1, 7, 6}, {2, 3, 9, 8}, {4, 5, 11, 10}, {7, 8, 14, 13}, {9, 10, 16, 15}, {12, 13, 19, 18},
    {14, 15, 21, 20}, {16, 17, 23, 22}, {19, 20, 26, 25}, {21, 22, 28, 27}, {24, 25, 31, 30}, {26, 27, 33, 32},
    {28, 29, 35, 34}}};
constexpr std::array <std::array <int, 3>, 41> sven_points{{
    {-75, -25, 0}, {-45, -25, 0}, {-45, 5, 0}, {-65, 5, 0}, {-65, 15, 0}, {-45, 15, 0}, {-45, 25, 0},
    {-75, 25, 0}, {-75, -5, 0}, {-55, -5, 0}, {-55, -15, 0}, {-75, -15, 0}, {-25, -25, 0}, {-15, -25, 0},
    {-5, 25, 0}, {-15, 25, 0}, {-20, -15, 0}, {-25, 25, 0}, {-35, 25, 0}, {5, -25, 0}, {35, -25, 0},
    {35, -15, 0}, {15, -15, 0}, {15, -5, 0}, {25, -5, 0}, {25, 5, 0}, {15, 5, 0}, {15, 15, 0}, {35, 15, 0},
    {35, 25, 0}, {5, 25, 0}, {45, -25, 0}, {55, -25, 0}, {55, 15, 0}, {65, -25, 0}, {75, -25, 0}, {75, 25, 0},
    {65, 25, 0}, {65, -15, 0}, {55, 25, 0}, {45, 25, 0}}};
constexpr std::array <std::array <std::size_t, 4>, 14> sven_planes{{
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
    {bas_hexagon, 0, "3D_13H, deca: a hexagonal solid open on two sides, its faces filled far to near."},
    {bas_cube, 3, "3D_13H, cube: a cube, its three nearest faces filled."},
    {bas_l4a, 0, "3D_13H, l4a: the letters L4A, flat polygons."},
    {{loes_points, loes_planes}, 0, "3D_13H, loes: the letters LOES, each at its own depth."},
    {{bar_points, bas_cube_faces}, 2, "3D_13H, bar: a bar, its four nearest faces filled."},
    {{tri_points, bas_cube_faces}, 1, "3D_13H, tri: a truncated pyramid, its five nearest faces filled."},
    {{bas_points, bas_planes}, 0, "3D_13H, bas: the letters BAS, flat polygons."},
    {{check_points, check_planes}, 0, "3D_13H, check: a chequerboard of thirteen squares."},
    {{sven_points, sven_planes}, 0, "3D_13H, sven: the letters SVEN, flat polygons."}}};

static_assert(std::ranges::all_of(objects, [](const object_mesh& o) {
    return o.mesh.points.size() <= most_points && o.first_drawn < o.mesh.faces.size();
}));

/**
 * @brief 3D_13H by Bas van Gaalen: one of nine objects of filled polygons turning in 3D and
 *        wandering round an ellipse, shaded by depth, on his u_3d and u_vga units.
 *
 * Each frame the program clears its screen, turns the object's corners by u_3d's rotate and
 * projects them by its conv3dto2d, sorts the faces by the mean depth of their corners with its
 * quicksort and fills them far to near with u_vga's polygon, from the object's first face drawn
 * on (the solids show only their nearest), in colour depth + 130 (DAC entries 1 to 255 a ramp of
 * blue-grey). The polygons are moved by (-64·cos, -32·sin) of the first two angles, the
 * tables being negated. The program is built with one object; here M moves to the next, the
 * angles going on.
 */
class polygoned_objects final : public screen_effect {
public:
    polygoned_objects();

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
    quad_filler m_polygon = quad_filler::u_vga();
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 128;
    std::uint8_t m_phiz = 0;
};

polygoned_objects::polygoned_objects()
    : screen_effect(mode_13h, frame_start::clear) {
    for (int i = 1; i <= 255; ++i) {
        screen().set_palette_color(i, dac_color(i / 16, i / 8, i / 4));
    }
}

void polygoned_objects::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_object = (m_object + 1) % objects.size();
    }
}

void polygoned_objects::frame() {
    const object_mesh& object = objects[m_object];
    std::array <int, most_points> xp{};
    std::array <int, most_points> yp{};
    std::array <int, most_points> z{};
    const u3d_tables& tables = u3d_unit_tables();
    for (std::size_t n = 0; n < object.mesh.points.size(); ++n) {
        const auto& [px, py, pz] = object.mesh.points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, tables);
        const neutrino::point s = u3d_project(r);
        xp[n] = s.x;
        yp[n] = s.y;
        z[n] = r.z();
    }
    const std::vector <face_depth> order = sort_faces(object.mesh.faces, z);
    const int xo = 160 + tables.cosine[m_phix] / 2;
    const int yo = 100 + tables.sine[m_phiy] / 4;
    for (std::size_t n = object.first_drawn; n < order.size(); ++n) {
        const auto& p = object.mesh.faces[order[n].face];
        m_polygon.fill(screen().pixels(), {xp[p[0]] + xo, xp[p[1]] + xo, xp[p[2]] + xo, xp[p[3]] + xo},
                       {yp[p[0]] + yo, yp[p[1]] + yo, yp[p[2]] + yo, yp[p[3]] + yo},
                       static_cast <std::uint8_t>(order[n].depth + 130));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 2);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 3);
}

} // namespace

std::unique_ptr <effect_base> make_polygoned_objects() {
    return std::make_unique <polygoned_objects>();
}

} // namespace demoscene
