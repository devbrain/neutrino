#include "fires.hh"
#include "../../bas_3d.hh"
#include "../../retrace_clock.hh"
#include "../../screen.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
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
class fired_cube final : public effect_base {
public:
    fired_cube();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) ← (c(x, y) + c(x-2, y+1) + c(x+1, y+1) + c(x, y+2)) / 4 - 1; faces 200 + 2·mean z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3D_FCUBE: a cube of filled faces, lit by their depth, turning and wandering, its colours "
               "rising through a fade and burning out.";
    }

private:
    void frame();
    void fadeout();

    // The corners, and the faces by their corners, from 0 where the program counts from 1
    static constexpr std::array <std::array <int, 3>, 8> points{{
        {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
        {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};
    static constexpr std::array <std::array <std::size_t, 4>, 6> planes{{
        {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};

    std::array <std::uint8_t, screen_pixel_count> m_virscr{};
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 0;
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    retrace_clock m_clock;
};

fired_cube::fired_cube() {
    for (std::uint8_t i = 0; i < 64; ++i) {
        const auto half = static_cast <std::uint8_t>(i >> 1);
        m_canvas.set_palette_color(i, neutrino::from_vga6(0, 0, 0));
        m_canvas.set_palette_color(64 + i, neutrino::from_vga6(0, 0, half));
        m_canvas.set_palette_color(128 + i, neutrino::from_vga6(i, half, static_cast <std::uint8_t>(31 - half)));
        m_canvas.set_palette_color(192 + i, neutrino::from_vga6(63, static_cast <std::uint8_t>(32 + half), 0));
    }
}

void fired_cube::frame() {
    std::array <int, 8> xp{};
    std::array <int, 8> yp{};
    std::array <int, 8> z{};
    for (std::size_t n = 0; n < points.size(); ++n) {
        int x = points[n][0];
        int y = points[n][1];
        z[n] = points[n][2];
        bas_3d::rotate(x, y, z[n], m_phix, m_phiy, m_phiz);
        bas_3d::conv3dto2d(xp[n], yp[n], x, y, z[n]);
        xp[n] += 160;
        yp[n] += 100;
    }
    std::array <int, 6> polyz{};
    std::array <int, 6> pind{};
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[n];
        polyz[n] = (z[p[0]] + z[p[1]] + z[p[2]] + z[p[3]]) / 4;
        pind[n] = static_cast <int>(n);
    }
    bas_3d::quicksort(polyz, pind);
    const int xo = bas_3d::ctab()[m_phix] / 2;
    const int yo = bas_3d::stab()[m_phix] / 3;
    for (std::size_t n = 0; n < planes.size(); ++n) {
        const auto& p = planes[static_cast <std::size_t>(pind[n])];
        bas_3d::polygon(m_virscr, xp[p[0]], yp[p[0]], xp[p[1]], yp[p[1]], xp[p[2]], yp[p[2]], xp[p[3]], yp[p[3]],
                        xo, yo, static_cast <std::uint8_t>(2 * polyz[n] + 200));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 3);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 2);
    fadeout();
}

void fired_cube::fadeout() {
    for (std::size_t y = 0; y < 175; ++y) {
        for (std::size_t x = 65; x < 270; ++x) {
            const std::size_t i = y * screen_width + x;
            int sum = m_virscr[i] + m_virscr[i + 318] + m_virscr[i + 640] + m_virscr[i + 321];
            sum /= 4;
            if (sum != 0) {
                --sum;
            }
            m_virscr[i] = static_cast <std::uint8_t>(sum);
        }
    }
}

void fired_cube::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        frame();
    }
}

void fired_cube::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < screen_height; ++y) {
            std::memcpy(px.row(y).data(), m_virscr.data() + static_cast <std::size_t>(y) * screen_width,
                        screen_width);
        }
    }
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_fired_cube() {
    return std::make_unique <fired_cube>();
}

} // namespace demoscene
