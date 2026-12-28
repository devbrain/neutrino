#include "solids.hh"
#include "../../bas_3d.hh"
#include "../../mode13h_program.hh"

#include <neutrino/input/input_snapshot.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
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
    std::span <const std::array <int, 3>> points;
    std::span <const std::array <std::size_t, 4>> planes;
    std::string_view description;
};

constexpr std::size_t most_points = 12;
constexpr std::size_t most_planes = 10;

constexpr std::array <object_mesh, 2> objects{{
    {cube_points, cube_planes, "3D_LINE, cube: a cube's edges, the faces turned away left out."},
    {deca_points, deca_planes, "3D_LINE, deca: a ten-faced solid's edges, the faces turned away left out."}}};

static_assert(std::ranges::all_of(objects, [](const object_mesh& o) {
    return o.points.size() <= most_points && o.planes.size() <= most_planes;
}));

/**
 * @brief 3D_LINE by Bas van Gaalen: hidden lines, an object's edges turning in 3D, the faces turned
 *        away from the eye left out, on his u_3d and u_vga units.
 *
 * Each frame the program turns the object's corners by u_3d's rotate, projects them by its
 * conv3dto2d into the middle of the screen, sorts the faces by the mean depth of their corners
 * with its quicksort, clears its screen and draws each face's four edges with u_vga's vga_line in
 * DAC entry 200, a blue-grey, where u_3d's checkfront says the face looks at the eye. The
 * program is built with one object; here M moves to the next, the angles going on.
 */
class hidden_lines final : public mode13h_program {
public:
    hidden_lines();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face drawn where (x3 - x1)·(y2 - y1) - (x2 - x1)·(y3 - y1) <= 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return objects[m_object].description;
    }

private:
    void frame() override;

    std::size_t m_object = 0;
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 128;
    std::uint8_t m_phiz = 0;
};

hidden_lines::hidden_lines() {
    for (int i = 1; i <= 255; ++i) {
        set_dac(i, i / 16, i / 8, i / 4);
    }
}

void hidden_lines::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_object = (m_object + 1) % objects.size();
    }
    mode13h_program::update(dt, in);
}

void hidden_lines::frame() {
    const object_mesh& object = objects[m_object];
    std::array <int, most_points> xp{};
    std::array <int, most_points> yp{};
    std::array <int, most_points> z{};
    for (std::size_t n = 0; n < object.points.size(); ++n) {
        int x = object.points[n][0];
        int y = object.points[n][1];
        z[n] = object.points[n][2];
        bas_3d::rotate(x, y, z[n], m_phix, m_phiy, m_phiz);
        bas_3d::conv3dto2d(xp[n], yp[n], x, y, z[n]);
        xp[n] += 160;
        yp[n] += 100;
    }
    const std::size_t faces = object.planes.size();
    std::array <int, most_planes> polyz{};
    std::array <int, most_planes> pind{};
    for (std::size_t n = 0; n < faces; ++n) {
        const auto& p = object.planes[n];
        polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(std::span(polyz).first(faces), std::span(pind).first(faces));
    const auto screen = virtual_screen();
    for (std::size_t n = 0; n < faces; ++n) {
        const auto& p = object.planes[static_cast <std::size_t>(pind[n])];
        if (!bas_3d::checkfront(xp[p[0]], yp[p[0]], xp[p[1]], yp[p[1]], xp[p[2]], yp[p[2]])) {
            for (std::size_t e = 0; e < 4; ++e) {
                const std::size_t from = p[e];
                const std::size_t to = p[(e + 1) % 4];
                bas_3d::vga_line(screen, xp[from], yp[from], xp[to], yp[to], 200);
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
