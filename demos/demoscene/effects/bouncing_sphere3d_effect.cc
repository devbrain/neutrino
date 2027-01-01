#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/matrix/matrix.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace demoscene {

namespace {

/**
 * @brief A bouncing ball of dots: points on a sphere, turned and projected, the ball moved along
 *        a parabola read from a table.
 *
 * The ball is ROT10's 100 points on a sphere of radius 30. Each frame they are turned by the
 * tumbling orientation and projected, x = cx - x·D/(z - D), y = cy - y·D/(z - D), D = 100, each
 * in entry z/2 + 32 (held to 1 to 64), so the near side is brighter; a dot above 45 gets a
 * neighbour on its right at half its entry. The centre's row is 35 + ptab[pc], a 256-entry table
 * that runs from 123 down to 0 and back to 126, pc stepping 120 entries a second, so the ball
 * rises from the floor and falls back on a parabola; across, it moves 75 pixels a second between
 * 45 and 275 and turns at either end. Its shadow is an ellipse on the floor, 4 pixels high
 * either side of its middle, that narrows as the ball rises. The second mode draws five rings of
 * latitude in lines instead of the dots; the third three smaller balls side by side, a quarter
 * of the table apart.
 *
 * After: the gallery's own, after the idea of ROT10.PAS (Bas van Gaalen); not a translation.
 * Space changes the mode, the arrows steer the turn, + and - change the speed, C the colours, R
 * starts again.
 */
class bouncing_sphere3d_effect final : public canvas_effect {
public:
    bouncing_sphere3d_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void init_points();

    static constexpr std::size_t dots_count = 100;
    std::array <euler::vec3 <float>, dots_count> m_dots{};

    int m_mode = 0;          // 0 = ROT10's dots, 1 = rings of latitude, 2 = three balls
    int m_theme = 0;         // 0 = ROT10's grey to light blue, 1 = green, 2 = amber

    float m_centre_x = 160.0f;
    float m_speed_x = 75.0f;
    float m_bounce_phase = 128.0f;
    float m_bounce_speed = 1.0f;

    spin m_spin{euler::vec3 <float>{0.8f, 1.2f, -0.6f}};
};

} // namespace

namespace {

// ROT10's bounce: the centre's row less 35, 123 down to 0 and back to 126 on a parabola
constexpr std::array <std::uint8_t, 256> bounce_heights = {{
    123,121,119,117,115,114,112,110,108,106,104,103,101,99,97,96,94,92,91,
    89,87,86,84,82,81,79,78,76,75,73,72,70,69,67,66,64,63,62,60,59,58,56,
    55,54,52,51,50,49,48,46,45,44,43,42,41,39,38,37,36,35,34,33,32,31,30,
    29,28,27,26,26,25,24,23,22,21,21,20,19,18,17,17,16,15,15,14,13,13,12,
    12,11,10,10,9,9,8,8,7,7,6,6,5,5,5,4,4,4,3,3,3,2,2,2,2,1,1,1,1,1,1,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,5,5,6,6,
    7,7,7,8,8,9,9,10,11,11,12,12,13,14,14,15,16,16,17,18,19,19,20,21,22,
    23,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,
    46,47,48,49,51,52,53,54,56,57,58,60,61,62,64,65,67,68,69,71,72,74,75,
    77,78,80,82,83,85,86,88,90,91,93,95,96,98,100,102,103,105,107,109,111,
    113,114,116,118,120,122,124,126
}};

// ROT10's 100 points on a sphere of radius 30
constexpr std::array <std::array <int, 3>, 100> sphere_points = {{
    {-18,24,2},{14,-19,19},{23,14,-13},{-1,22,-20},{-3,1,30},{-1,5,30},
    {-11,-27,-4},{-1,0,-30},{-12,-11,25},{-18,-13,20},{-3,12,27},
    {-27,6,-13},{-30,-1,1},{-6,-9,-28},{4,-28,11},{2,22,-20},{-5,1,-30},
    {2,1,30},{-7,21,21},{-7,18,-23},{17,-22,-11},{-10,5,28},{0,-1,30},
    {11,-25,-13},{-6,-28,-10},{13,12,-24},{0,0,-30},{-20,21,8},{-3,-30,-4},
    {16,7,-24},{13,-4,-27},{4,-9,-28},{-10,-1,-28},{-19,-22,-8},{7,-6,29},
    {-16,-22,-13},{23,6,-18},{22,-7,-19},{-5,3,-30},{-3,5,-29},{12,0,28},
    {-6,13,-26},{24,-16,-8},{-7,23,18},{-10,28,-5},{21,20,8},{19,-5,23},
    {0,10,-28},{23,13,-14},{4,-6,29},{19,12,20},{8,-17,-23},{17,21,13},
    {-16,3,25},{-2,4,30},{-24,17,3},{-2,-1,-30},{-9,-8,27},{-10,4,-28},
    {10,-19,21},{3,22,-20},{-6,1,29},{-22,-21,3},{0,-1,-30},{30,1,4},
    {-29,7,-1},{-6,23,-18},{-10,-28,3},{-3,10,-28},{16,-23,-10},
    {-8,23,-17},{-6,3,29},{2,-19,24},{-13,14,-23},{13,-26,9},{-17,21,-12},
    {8,2,29},{16,-13,22},{9,9,27},{7,-15,25},{-25,16,-2},{-1,-3,-30},
    {18,0,-24},{12,-3,27},{3,3,-30},{-22,-16,-13},{-5,-5,29},{21,-14,-16},
    {3,21,21},{21,-20,-8},{27,6,12},{-13,-13,-23},{1,11,-28},{25,-14,-9},
    {3,1,-30},{-2,-3,-30},{1,2,30},{8,20,21},{-20,22,6},{11,13,25}
}};

} // namespace

bouncing_sphere3d_effect::bouncing_sphere3d_effect() {
    init_points();
    reset();
}

void bouncing_sphere3d_effect::init_points() {
    for (std::size_t i = 0; i < dots_count; ++i) {
        m_dots[i] = euler::vec3 <float>{
            static_cast <float>(sphere_points[i][0]),
            static_cast <float>(sphere_points[i][1]),
            static_cast <float>(sphere_points[i][2])
        };
    }
}

void bouncing_sphere3d_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_centre_x = 160.0f;
    m_speed_x = 75.0f;
    m_bounce_phase = 128.0f;
    m_bounce_speed = 1.0f;
    m_spin.reset();
}

void bouncing_sphere3d_effect::init_palette() {
    switch (m_theme) {
    case 0: { // ROT10's palette, grey to light blue
        // for i := 1 to 64 do setpal(i, 10+i div 3, 10+i div 2, i);
        // The DAC keeps a channel's low 6 bits: entry 64's blue of 64 shows as 0, as on a VGA.
        for (int i = 1; i <= 64; ++i) {
            canvas().set_palette_color(static_cast <std::uint8_t>(i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(10 + i / 3),
                                                           static_cast <std::uint8_t>(10 + i / 2),
                                                           static_cast <std::uint8_t>(i & 63)));
        }
        set_palette_gradient(canvas(), {{65, {120, 180, 255}}, {255, {255, 255, 255}}});
        break;
    }
    case 1: // green
        set_palette_curve(canvas(), 0, 255, power_ramp{{60.0f, 2.0f}, {225.0f, 1.0f, 30.0f}, {80.0f}});
        break;
    case 2: // amber
        set_palette_curve(canvas(), 0, 255, power_ramp{{300.0f}, {210.0f, 2.0f}, {70.0f, 3.0f}});
        break;
    }
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
}

void bouncing_sphere3d_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, 3);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 3);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_bounce_speed = euler::clamp(m_bounce_speed + 0.8f * delta * held_plus_minus(in), 0.4f, 2.5f);

    m_spin.steer(held_arrows(in), delta);

    m_spin.advance(delta);

    // Across, turning at the walls
    m_centre_x += m_speed_x * delta * m_bounce_speed;
    if (m_centre_x < 45.0f) {
        m_centre_x = 45.0f;
        m_speed_x = -m_speed_x;
    } else if (m_centre_x > 275.0f) {
        m_centre_x = 275.0f;
        m_speed_x = -m_speed_x;
    }

    // On through the bounce table, round its 256 entries
    m_bounce_phase = euler::mod(m_bounce_phase + delta * 120.0f * m_bounce_speed, 256.0f);
}

void bouncing_sphere3d_effect::draw() {
    canvas().clear(0);
    constexpr float dist = 100.0f;

    const auto mat = m_spin.orientation().to_matrix3();

    const int bounce_y = 35 + bounce_heights[static_cast <std::size_t>(m_bounce_phase) & 255];
    const float center_x = m_centre_x;

    WITH_PIXELS(canvas(), pixels) {
        // The shadow, narrower the higher the ball
        const int shadow_y = 175;
        const int shadow_x = static_cast <int>(center_x);
        const int shadow_r = euler::max(6, 32 - (175 - bounce_y) / 4);

        const neutrino::rect shadow_box{shadow_x - shadow_r, shadow_y - 4, 2 * shadow_r + 1, 9};
        shade_pixels(pixels, shadow_box, [&](int px, int py) -> std::optional <std::uint8_t> {
            const int dx = px - shadow_x;
            const int dy = py - shadow_y;
            if ((dx * dx) / static_cast <float>(shadow_r * shadow_r) + (dy * dy) / 16.0f <= 1.0f) {
                return std::uint8_t{12};
            }
            return std::nullopt;
        });

        // Mode 0: ROT10's dots
        if (m_mode == 0) {
            for (std::size_t n = 0; n < dots_count; ++n) {
                const euler::vec3 <float> r = mat * m_dots[n];
                const float rx = r.x();
                const float ry = r.y();
                const float rz = r.z();

                const float denom = rz - dist;
                if (euler::abs(denom) > 1.0f) {
                    // ROT10's projection, with 35 here for its 50:
                    // xp := objx + (-x*dist) div (z-dist)
                    // yp := 50 + ptab[pc] + (-y*dist) div (z-dist)
                    const int sx = static_cast <int>(center_x + (-rx * dist) / denom);
                    const int sy = static_cast <int>(static_cast <float>(bounce_y) + (-ry * dist) / denom);

                    if (sx >= 0 && sx < screen_width && sy >= 0 && sy < screen_height) {
                        // ROT10 color: z div 2 + 32 (clamped to 1..64)
                        const int col_val = euler::clamp(static_cast <int>(rz * 0.5f) + 32, 1, 64);
                        pixels.row(sy)[static_cast <std::size_t>(sx)] = static_cast <std::uint8_t>(col_val);

                        if (col_val > 45 && sx + 1 < screen_width) {
                            pixels.row(sy)[static_cast <std::size_t>(sx + 1)] = static_cast <std::uint8_t>(col_val / 2);
                        }
                    }
                }
            }
        }
        // Mode 2: three balls, three quarters the size, of every other dot, a quarter of the bounce apart
        else if (m_mode != 1) {
            constexpr std::array <float, 3> x_offsets = {-45.0f, 0.0f, 45.0f};
            constexpr std::array <int, 3> phase_offsets = {0, 64, 128};

            for (std::size_t s = 0; s < 3; ++s) {
                const std::size_t phase = static_cast <std::size_t>(m_bounce_phase) + phase_offsets[s];
                const int s_bounce_y = 35 + bounce_heights[phase & 255];
                const float s_center_x = euler::clamp(center_x + x_offsets[s], 35.0f, 285.0f);

                for (std::size_t n = 0; n < dots_count; n += 2) {
                    const euler::vec3 <float> r = mat * (m_dots[n] * 0.75f);
                    const float rx = r.x();
                    const float ry = r.y();
                    const float rz = r.z();

                    const float denom = rz - dist;
                    const int sx = static_cast <int>(s_center_x + (-rx * dist) / denom);
                    const int sy = static_cast <int>(static_cast <float>(s_bounce_y) + (-ry * dist) / denom);

                    if (sx >= 0 && sx < screen_width && sy >= 0 && sy < screen_height) {
                        const int col = euler::clamp(static_cast <int>(rz * 0.5f) + 32, 1, 64);
                        pixels.row(sy)[static_cast <std::size_t>(sx)] = static_cast <std::uint8_t>(col);
                    }
                }
            }
        }
    }

    // Mode 1: five rings of latitude in lines, over the shadow
    if (m_mode == 1) {
        constexpr int ring_steps = 24;
        constexpr float radius = 30.0f;

        for (int ring = -2; ring <= 2; ++ring) {
            const float lat_y = (static_cast <float>(ring) / 3.0f) * radius;
            const float lat_r = euler::sqrt(euler::max(0.0f, radius * radius - lat_y * lat_y));

            int prev_sx = -1, prev_sy = -1;
            for (int s = 0; s <= ring_steps; ++s) {
                const euler::radian <float> angle{(static_cast <float>(s) / static_cast <float>(ring_steps))
                                                 * euler::constants <float>::two_pi};
                // The ring's point in x and z
                const auto ring_point = euler::point2 <float>::polar(lat_r, angle);
                const euler::vec3 <float> r = mat * euler::vec3 <float>{ring_point.x, lat_y, ring_point.y};
                const float rx = r.x();
                const float ry = r.y();
                const float rz = r.z();

                const float denom = rz - dist;
                const int sx = static_cast <int>(center_x + (-rx * dist) / denom);
                const int sy = static_cast <int>(static_cast <float>(bounce_y) + (-ry * dist) / denom);

                if (prev_sx >= 0) {
                    const auto col =
                        static_cast <std::uint8_t>(euler::clamp(static_cast <int>(rz * 0.5f) + 36, 10, 64));
                    canvas().draw_line(prev_sx, prev_sy, sx, sy, col);
                }
                prev_sx = sx; prev_sy = sy;
            }
        }
    }
}

namespace {
const registration card{{
    .number = 38,
    .name = "3D Bouncing & Rotating Sphere",
    .summary = "A spinning ball bouncing in a room",
    .original_file = "the gallery's own, after ROT10.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "Xp = obj_x + (-x·D)/(z-D); Yp = 35 + ptab[pc] + (-y·D)/(z-D)",
    .description = "A turning ball of dots bouncing between the walls on a parabola read from a table, over its "
                   "shadow.",
    .controls_hint = "Space: Sphere Mode | Arrows: Pitch/Yaw | +/-: Bounce Speed | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <bouncing_sphere3d_effect>();
    }}};
} // namespace

} // namespace demoscene
