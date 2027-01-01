#include "fires.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../raster/pixel_passes.hh"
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
 * @brief Fire from a cube: its faces filled each frame into a screen that is never cleared, and
 *        a mean of four pixels below each pixel carrying their colours up and dimming them.
 *
 * Each frame the cube's eight corners are turned about three axes by angles of 256 steps and
 * projected, its faces sorted by the mean depth of their corners and filled far to near, each in
 * colour 200 + 2·depth, the whole moved along a path of the x angle: half its cosine across, a
 * third of its sine down. Then over columns 65 to 269 of rows 0 to 174 each pixel becomes the
 * mean of itself, the pixel two left of it a row down, the one right of it a row down and the one
 * two rows down, less 1. The means read from below, so the faces' yellows and oranges rise and
 * burn out through purple and blue to black; only this fade takes an old face away, and the path
 * keeps the cube inside the box the fade goes over.
 *
 * Port notes: 3D_FCUBE.PAS by Bas van Gaalen (1994), turned and projected by his u_3d unit. The
 * faces count their corners from 0 where the program counts from 1.
 */
class fired_cube final : public screen_effect {
public:
    fired_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (c(x, y) + c(x-2, y+1) + c(x+1, y+1) + c(x, y+2)) / 4 - 1; faces 200 + 2·mean z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D_FCUBE: a cube of filled faces, lit by their depth, turning and wandering, its colours "
               "rising through a fade and burning out.";
    }

private:
    void frame() override;
    void fadeout();

    // The corners, and the faces by their corners, from 0 where the program counts from 1
    static constexpr std::array <mesh_point, 8> points{{
        {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
        {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};

    quad_filler m_polygon = quad_filler::inset_by_one();
    byte_angles m_angles{};
};

fired_cube::fired_cube()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 0; i < 64; ++i) {
        const int half = i >> 1;
        screen().set_palette_color(i, dac_color(0, 0, 0));
        screen().set_palette_color(64 + i, dac_color(0, 0, half));
        screen().set_palette_color(128 + i, dac_color(i, half, 31 - half));
        screen().set_palette_color(192 + i, dac_color(63, 32 + half, 0));
    }
}

void fired_cube::frame() {
    std::array <int, 8> screen_x{};
    std::array <int, 8> screen_y{};
    std::array <int, 8> z{};
    const trig_tables& tables = negated_trig_tables();
    for (std::size_t n = 0; n < points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(points[n], m_angles, tables);
        const neutrino::point s = perspective_project(r, eye_distance, screen().centre());
        screen_x[n] = s.x;
        screen_y[n] = s.y;
        z[n] = r.z();
    }
    const int offset_x = tables.cosine[m_angles.x] / 2;
    const int offset_y = tables.sine[m_angles.x] / 3;
    for (const face_depth& f : sort_faces(cube_faces, z)) {
        const auto& p = cube_faces[f.face];
        m_polygon.fill(screen().pixels(),
                       {screen_x[p[0]] + offset_x, screen_x[p[1]] + offset_x, screen_x[p[2]] + offset_x,
                        screen_x[p[3]] + offset_x},
                       {screen_y[p[0]] + offset_y, screen_y[p[1]] + offset_y, screen_y[p[2]] + offset_y,
                        screen_y[p[3]] + offset_y},
                       static_cast <std::uint8_t>(2 * f.depth + 200));
    }
    m_angles.advance(2, 3, -2);
    fadeout();
}

void fired_cube::fadeout() {
    // Itself, two left a row down, one right a row down and two rows down
    mean4_in_place(screen().pixels(), screen_width,
                   {.first_row = 0, .end_row = 175, .first_column = 65, .end_column = 270,
                    .taps = {0, screen_width - 2, screen_width + 1, 2 * screen_width}},
                   less_one);
}

} // namespace

std::unique_ptr <effect_base> make_fired_cube() {
    return std::make_unique <fired_cube>();
}

} // namespace demoscene
