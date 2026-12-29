#include "fires.hh"
#include "../../bas_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/u3d.hh"
#include "../../geometry/meshes.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief 3D_FCUBE by Bas van Gaalen (1994): a cube of filled faces turning about three axes,
 *        set on fire, in mode 13h.
 *
 * Each frame his u_3d unit turns and projects the cube's corners, sorts its faces by the mean
 * depth of their corners and fills them far to near, a face in colour 200 + 2 · its depth, all
 * moved along a path: half the cosine table across and a third of the sine table down, at the x
 * angle. Then the fire: over columns 65 to 269 of rows 0 to 174 a pixel becomes the mean of
 * itself, the pixel two left of it a row down, the one right of it a row down and the one two
 * rows down, less 1, so the faces' yellows and oranges rise and burn out through purple and blue
 * to black. The screen is never cleared: only the fade takes the faces away, and the cube's
 * path keeps it inside the columns and rows the fade goes over. The program draws as fast as the
 * machine runs; the port draws a frame a retrace.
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
    static constexpr std::array <std::array <int, 3>, 8> points{{
        {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
        {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};

    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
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
    std::array <int, 8> xp{};
    std::array <int, 8> yp{};
    std::array <int, 8> z{};
    const u3d_tables& tables = u3d_unit_tables();
    for (std::size_t n = 0; n < points.size(); ++n) {
        const auto& [px, py, pz] = points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, tables);
        const neutrino::point s = u3d_project(r, u3d_eye_distance, {160, 100});
        xp[n] = s.x;
        yp[n] = s.y;
        z[n] = r.z();
    }
    const int xo = tables.cosine[m_phix] / 2;
    const int yo = tables.sine[m_phix] / 3;
    for (const face_depth& f : sort_faces(bas_cube_faces, z)) {
        const auto& p = bas_cube_faces[f.face];
        bas_3d::polygon(screen().pixels(), xp[p[0]], yp[p[0]], xp[p[1]], yp[p[1]], xp[p[2]], yp[p[2]], xp[p[3]],
                        yp[p[3]], xo, yo, static_cast <std::uint8_t>(2 * f.depth + 200));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 3);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 2);
    fadeout();
}

void fired_cube::fadeout() {
    const auto virscr = screen().pixels();
    for (std::size_t y = 0; y < 175; ++y) {
        for (std::size_t x = 65; x < 270; ++x) {
            const std::size_t i = y * screen_width + x;
            int sum = virscr[i] + virscr[i + 318] + virscr[i + 640] + virscr[i + 321];
            sum /= 4;
            if (sum != 0) {
                --sum;
            }
            virscr[i] = static_cast <std::uint8_t>(sum);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_fired_cube() {
    return std::make_unique <fired_cube>();
}

} // namespace demoscene
