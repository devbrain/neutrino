#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/spin.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A funnel of points: a 13 by 13 grid with a bump of heights over it, turned in 3D and
 *        projected in perspective, each point coloured by its depth.
 *
 * The 169 points lie 12 apart, their heights rising to 99 at the middle, less 40 so that the
 * funnel turns about its middle; Up and Down scale the heights. Each frame the points are turned
 * by the spin's quaternion and projected, x' = 160 + x·Zc/(Zc - z) and the same for y, with the
 * camera Zc = 300 away and the whole scaled by the zoom. A point's colour is 30 + z/8, so the
 * nearer it is the brighter. The first mode draws the points, those near the top of the bump as
 * bigger dots; the second joins each point to its neighbours in its row and column; the third
 * draws every other line, dimmed, and 160 particles on circles round the middle, each turning at
 * 45/√r radians a second for its radius r, at a height of 55 - 320/(r + 6) times the depth,
 * spread by up to ±2.4.
 *
 * After: the gallery's own, after the idea of ROT7.PAS (Bas van Gaalen), its points and its
 * projection ROT7.PAS's; not a translation. Space changes the mode, Left and Right turn the
 * funnel, Up and Down change its depth, W and S zoom, C changes the palette and R resets.
 */
class gravitational_well_effect final : public canvas_effect {
public:
    gravitational_well_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void init_grid();
    void init_particles();

    static constexpr int grid_size = 13;
    static constexpr int total_grid_points = grid_size * grid_size;
    std::array <euler::vec3 <float>, total_grid_points> m_base_points{};

    struct particle {
        float radius;
        euler::radian <float> angle;
        float speed;
        float z_offset;
        std::uint8_t color;
    };
    static constexpr std::size_t particle_count = 160;
    std::vector <particle> m_particles;

    enum class look { points, grid_lines, lines_and_particles, count };
    look m_mode = look::points;
    enum class theme { green_to_pale_cyan, violet, amber, count };
    theme m_theme = theme::green_to_pale_cyan;
    float m_well_depth = 1.0f;
    float m_zoom = 140.0f;

    spin m_spin{euler::vec3 <float>{-0.25f, 0.5f, 0.25f}};
};

} // namespace

namespace {

// ROT7.PAS's 169 points: a 13 by 13 grid, 12 apart, under a bump of heights
constexpr std::array <std::array <int, 3>, 169> funnel_points = {{
    {-75,-75,1},{-75,-63,2},{-75,-51,4},{-75,-39,6},
    {-75,-27,8},{-75,-15,10},{-75,-3,11},{-75,9,10},{-75,21,9},
    {-75,33,7},{-75,45,5},{-75,57,3},{-75,69,2},{-63,-75,2},
    {-63,-63,4},{-63,-51,7},{-63,-39,11},{-63,-27,15},{-63,-15,19},
    {-63,-3,20},{-63,9,20},{-63,21,17},{-63,33,13},{-63,45,9},
    {-63,57,6},{-63,69,3},{-51,-75,4},{-51,-63,7},{-51,-51,12},
    {-51,-39,19},{-51,-27,26},{-51,-15,32},{-51,-3,35},{-51,9,34},
    {-51,21,30},{-51,33,23},{-51,45,16},{-51,57,10},{-51,69,5},
    {-39,-75,6},{-39,-63,11},{-39,-51,19},{-39,-39,30},{-39,-27,41},
    {-39,-15,50},{-39,-3,54},{-39,9,53},{-39,21,46},{-39,33,35},
    {-39,45,24},{-39,57,15},{-39,69,8},{-27,-75,8},{-27,-63,15},
    {-27,-51,26},{-27,-39,41},{-27,-27,56},{-27,-15,68},{-27,-3,74},
    {-27,9,72},{-27,21,63},{-27,33,48},{-27,45,33},{-27,57,20},
    {-27,69,11},{-15,-75,10},{-15,-63,19},{-15,-51,32},{-15,-39,50},
    {-15,-27,68},{-15,-15,84},{-15,-3,91},{-15,9,88},{-15,21,77},
    {-15,33,59},{-15,45,41},{-15,57,25},{-15,69,14},{-3,-75,11},
    {-3,-63,20},{-3,-51,35},{-3,-39,54},{-3,-27,74},{-3,-15,91},
    {-3,-3,99},{-3,9,96},{-3,21,84},{-3,33,64},{-3,45,44},
    {-3,57,27},{-3,69,15},{9,-75,10},{9,-63,20},{9,-51,34},
    {9,-39,53},{9,-27,72},{9,-15,88},{9,-3,96},{9,9,94},
    {9,21,81},{9,33,63},{9,45,43},{9,57,26},{9,69,14},
    {21,-75,9},{21,-63,17},{21,-51,30},{21,-39,46},{21,-27,63},
    {21,-15,77},{21,-3,84},{21,9,81},{21,21,70},{21,33,54},
    {21,45,37},{21,57,23},{21,69,12},{33,-75,7},{33,-63,13},
    {33,-51,23},{33,-39,35},{33,-27,48},{33,-15,59},{33,-3,64},
    {33,9,63},{33,21,54},{33,33,42},{33,45,29},{33,57,18},
    {33,69,10},{45,-75,5},{45,-63,9},{45,-51,16},{45,-39,24},
    {45,-27,33},{45,-15,41},{45,-3,44},{45,9,43},{45,21,37},
    {45,33,29},{45,45,20},{45,57,12},{45,69,7},{57,-75,3},
    {57,-63,6},{57,-51,10},{57,-39,15},{57,-27,20},{57,-15,25},
    {57,-3,27},{57,9,26},{57,21,23},{57,33,18},{57,45,12},
    {57,57,7},{57,69,4},{69,-75,2},{69,-63,3},{69,-51,5},
    {69,-39,8},{69,-27,11},{69,-15,14},{69,-3,15},{69,9,14},
    {69,21,12},{69,33,10},{69,45,7},{69,57,4},{69,69,2}
}};

} // namespace

gravitational_well_effect::gravitational_well_effect() {
    init_grid();
    init_particles();
    reset();
}

void gravitational_well_effect::init_grid() {
    for (std::size_t i = 0; i < total_grid_points; ++i) {
        m_base_points[i] = euler::vec3 <float>{
            static_cast <float>(funnel_points[i][0]),
            static_cast <float>(funnel_points[i][1]),
            static_cast <float>(funnel_points[i][2]) - 40.0f // so the funnel turns about its middle
        };
    }
}

void gravitational_well_effect::init_particles() {
    m_particles.resize(particle_count);
    for (std::size_t i = 0; i < particle_count; ++i) {
        const float r = 12.0f + static_cast <float>(i % 30) * 2.8f + (i * 0.15f);
        const float angle = (static_cast <float>(i) * 2.39996f); // the golden angle apart
        const float speed = 18.0f / euler::sqrt(r);             // the nearer the middle, the faster
        m_particles[i] = particle{
            .radius = r,
            .angle = euler::radian <float>(angle),
            .speed = speed,
            .z_offset = (static_cast <int>(i % 7) - 3) * 0.8f,
            .color = static_cast <std::uint8_t>(40 + (i % 23))
        };
    }
}

void gravitational_well_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_spin.reset();
    m_well_depth = 1.0f;
    m_zoom = 140.0f;
}

void gravitational_well_effect::init_palette() {
    switch (m_theme) {
    case theme::green_to_pale_cyan: { // ROT7.PAS's greens for 0 to 63, then green to pale cyan
        for (int i = 0; i < 64; ++i) {
            // port[$3C9] := I div 3; I; I div 2;
            canvas().set_palette_color(static_cast <std::uint8_t>(i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(i / 3),
                                                           static_cast <std::uint8_t>(i),
                                                           static_cast <std::uint8_t>(i / 2)));
        }
        set_palette_gradient(canvas(), {{64, {0, 180, 120}}, {255, {180, 255, 255}}});
        break;
    }
    case theme::violet: // dark blue through violet to lilac
        set_palette_curve(canvas(), 0, 255, power_ramp{{220.0f}, {140.0f, 2.0f}, {215.0f, 1.0f, 40.0f}});
        break;
    case theme::amber: // black through red and amber to pale yellow
        set_palette_curve(canvas(), 0, 255, power_ramp{{320.0f}, {230.0f, 2.0f}, {180.0f, 3.0f}});
        break;
    case theme::count:
        break;
    }
}

void gravitational_well_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, look::count);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, theme::count);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_zoom = euler::clamp(m_zoom + 80.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 60.0f, 280.0f);

    // Up deepens the well and Down flattens it; Left and Right turn it
    const euler::vec2 <float> arrows = held_arrows(in);
    m_well_depth = euler::clamp(m_well_depth + 1.2f * delta * -arrows.y(), 0.1f, 2.5f);
    m_spin.steer(euler::vec2 <float>{arrows.x(), 0.0f}, delta);

    m_spin.advance(delta);

    // The particles turn on their circles, each angle kept within one turn
    for (auto& p : m_particles) {
        p.angle = euler::radian <float>(
            euler::mod(p.angle.value() + p.speed * delta * 2.5f, euler::constants <float>::two_pi));
    }
}

void gravitational_well_effect::draw() {
    canvas().clear(0);

    constexpr int zc = 300; // the camera's distance, ROT7.PAS's

    // The grid's points deepened, turned and projected
    std::array <neutrino::point, total_grid_points> pos{};
    std::array <std::uint8_t, total_grid_points> col{};
    std::array <bool, total_grid_points> visible{};

    for (std::size_t i = 0; i < total_grid_points; ++i) {
        euler::vec3 <float> pt = m_base_points[i];
        pt[2] *= m_well_depth;

        const euler::vec3 <float> rot = m_spin.orientation().rotate(pt);

        // ROT7.PAS's projection, Xp := (Xc*Z - X*Zc) div (Z - Zc), with Xc = 0 and the zoom
        const float z = rot.z();
        const float denom = z - static_cast <float>(zc);
        if (euler::abs(denom) > 1.0f) {
            const int sx = static_cast <int>(
                euler::floor(160.0f + (-rot.x() * static_cast <float>(zc) * (m_zoom / 140.0f)) / denom));
            const int sy = static_cast <int>(
                euler::floor(100.0f + (-rot.y() * static_cast <float>(zc) * (m_zoom / 140.0f)) / denom));

            pos[i] = neutrino::point{sx, sy};

            // Depth colouring after ROT7's 30 + round(Z / 8), here truncated
            const int base_c = 30 + static_cast <int>(z * 0.125f);
            col[i] = static_cast <std::uint8_t>(euler::clamp(base_c, 4, 62));

            visible[i] = (sx >= 0 && sx < screen_width && sy >= 0 && sy < screen_height);
        } else {
            visible[i] = false;
        }
    }

    // A dot, 1, and one with arms to its right and below, 2
    static constexpr std::array <std::uint8_t, 1> dot_weights{1};
    static constexpr std::array <std::uint8_t, 4> glowing_dot_weights{1, 2, 2, 0};
    const footprint dot{1, 1, {0, 0}, dot_weights};
    const footprint glowing_dot{2, 2, {0, 0}, glowing_dot_weights};

    // The points, those above 70 on the bump as bigger dots
    if (m_mode == look::points) {
        WITH_PIXELS(canvas(), pixels) {
            for (std::size_t i = 0; i < total_grid_points; ++i) {
                if (visible[i]) {
                    const footprint& shape = funnel_points[i][2] > 70 ? glowing_dot : dot;
                    const std::uint8_t c = col[i];
                    stamp(pixels, pos[i], shape, [c](std::uint8_t, std::uint8_t weight) {
                        return weight == 1 ? c : static_cast <std::uint8_t>(c + 1);
                    });
                }
            }
        }
    }
    // Each point joined to the next in its row and its column, the point brighter
    else if (m_mode == look::grid_lines) {
        for (int r = 0; r < grid_size; ++r) {
            for (int c = 0; c < grid_size; ++c) {
                const int idx = r * grid_size + c;
                if (!visible[idx]) continue;

                if (c + 1 < grid_size) {
                    const int next_c = r * grid_size + (c + 1);
                    if (visible[next_c]) {
                        canvas().draw_line(pos[idx], pos[next_c], col[idx]);
                    }
                }
                if (r + 1 < grid_size) {
                    const int next_r = (r + 1) * grid_size + c;
                    if (visible[next_r]) {
                        canvas().draw_line(pos[idx], pos[next_r], col[idx]);
                    }
                }

                canvas().draw_point(pos[idx], static_cast <std::uint8_t>(col[idx] + 2));
            }
        }
    }
    // Every other row's and column's lines, dimmed, and the particles
    else {
        for (int r = 0; r < grid_size; r += 2) {
            for (int c = 0; c < grid_size; ++c) {
                const int idx = r * grid_size + c;
                if (c + 1 < grid_size && visible[idx] && visible[idx + 1]) {
                    canvas().draw_line(pos[idx], pos[idx + 1], static_cast <std::uint8_t>(col[idx] / 2));
                }
            }
        }
        for (int c = 0; c < grid_size; c += 2) {
            for (int r = 0; r < grid_size; ++r) {
                const int idx = r * grid_size + c;
                const int next_r = (r + 1) * grid_size + c;
                if (r + 1 < grid_size && visible[idx] && visible[next_r]) {
                    canvas().draw_line(pos[idx], pos[next_r], static_cast <std::uint8_t>(col[idx] / 2));
                }
            }
        }

        WITH_PIXELS(canvas(), pixels) {
            for (const auto& p : m_particles) {
                const auto on_disk = euler::point2 <float>::polar(p.radius, p.angle);
                // A height that rises with the radius, toward 55
                const float pz_pos = (55.0f - (320.0f / (p.radius + 6.0f))) * m_well_depth + p.z_offset;

                const euler::vec3 <float> pt{on_disk.x, on_disk.y, pz_pos};
                const euler::vec3 <float> rot = m_spin.orientation().rotate(pt);

                const float z = rot.z();
                const float denom = z - static_cast <float>(zc);
                if (euler::abs(denom) > 1.0f) {
                    const int sx = static_cast <int>(
                        euler::floor(160.0f + (-rot.x() * static_cast <float>(zc) * (m_zoom / 140.0f)) / denom));
                    const int sy = static_cast <int>(
                        euler::floor(100.0f + (-rot.y() * static_cast <float>(zc) * (m_zoom / 140.0f)) / denom));

                    const auto c = static_cast <std::uint8_t>(euler::clamp(35 + static_cast <int>(z * 0.15f), 10, 63));
                    stamp(pixels, {sx, sy}, glowing_dot, [c](std::uint8_t, std::uint8_t weight) {
                        return weight == 1 ? c : static_cast <std::uint8_t>(c / 2);
                    });
                }
            }
        }
    }
}

namespace {
const registration card{{
    .number = 29,
    .name = "3D Gravitational Well",
    .summary = "A gravity well and its accretion disk",
    .original_file = "the gallery's own, after ROT7.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "z = -M / √(x²+y²); Xp = (Xc·Z - X·Zc) / (Z - Zc)",
    .description = "ROT7.PAS's funnel of points turned in 3D and coloured by depth, drawn as points, as a grid "
                   "of lines, or with a disk of particles circling its middle.",
    .controls_hint = "Space: Display Mode | Left/Right: Orbit | W/S: Zoom | Up/Down: Depth | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <gravitational_well_effect>();
    }}};
} // namespace

} // namespace demoscene
