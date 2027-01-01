#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A radar scope: a beam sweeping round, its trail fading as a phosphor's glow does.
 *
 * The canvas is never cleared, and a palette index is a brightness: 1 to 30 the dim grid, 31 to
 * 230 the trail's colour, 231 to 255 brighter up to white. 60 times a second every index above 33
 * drops by 3 and 31 to 33 drop to 0, so what the beam drew fades to black in about a second and a
 * quarter; the grid, three range rings and a dotted cross, is drawn again only over dark pixels.
 * The beam is a line from the centre to the scope's edge at index 255, with two lines at 210 and
 * 160 just behind it. Seven contacts drift and bounce off the scope's edge; a contact lights up
 * when the beam passes within 0.12 radians of it and dims over about two seconds, drawn as a dot
 * of 200 to 255 and a line along its heading of up to 160.
 *
 * After: the gallery's own, after the idea of SWEEP.PAS (Bas van Gaalen); not a translation.
 * Space puts the contacts back, C changes the colours (green, amber, blue), M shows or hides the
 * grid, Up and Down change the sweep's speed, and R starts over.
 */
class radar_sweep_effect final : public canvas_effect {
public:
    radar_sweep_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the phosphor's decay, the beam and the contacts.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();

    struct target_blip {
        euler::vec2 <float> pos;
        euler::vec2 <float> vel;
        float intensity = 0.0f;
    };

    void init_palette();
    void reset_targets();

    std::vector <target_blip> m_targets;

    euler::radian <float> m_angle{0.0f}; // the beam's, in [0, 2π)
    float m_sweep_speed = 2.0f; // Radians per second

    bool m_show_grid = true;
    int m_color_theme = 0; // 0 = P31 Green, 1 = P20 Amber, 2 = Sonar Blue
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// P31 green phosphor
constexpr neutrino::palette_stop p31_green[] = {
    {0, {0, 20, 0}}, {30, {10, 65, 15}},           // 1..30: the dim grid
    {31, {0, 60, 0}}, {230, {60, 240, 80}},        // 31..230: the fading trail
    {231, {80, 255, 100}}, {255, {255, 255, 255}}  // 231..255: the beam and the contacts, to white
};
// P20 amber phosphor
constexpr neutrino::palette_stop p20_amber[] = {
    {0, {25, 10, 0}}, {30, {70, 35, 0}},
    {31, {80, 40, 0}}, {230, {245, 190, 30}},
    {231, {255, 190, 60}}, {255, {255, 255, 255}}
};
// A sonar's blue
constexpr neutrino::palette_stop sonar_blue[] = {
    {0, {0, 15, 25}}, {30, {0, 50, 70}},
    {31, {0, 60, 90}}, {230, {40, 210, 250}},
    {231, {100, 210, 255}}, {255, {255, 255, 255}}
};
constexpr std::array <palette_theme, 3> themes{p31_green, p20_amber, sonar_blue};

} // namespace

radar_sweep_effect::radar_sweep_effect() {
    reset();
}

void radar_sweep_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    // 0: the tube's near-black
    canvas().set_palette_color(0, neutrino::color(4, 6, 8));
}

void radar_sweep_effect::reset_targets() {
    m_targets.clear();
    // Seven contacts, each drifting at its own velocity
    m_targets.push_back({{130.0f,  60.0f}, { 4.0f,  2.0f}, 0.0f});
    m_targets.push_back({{205.0f,  75.0f}, {-3.0f,  1.5f}, 0.0f});
    m_targets.push_back({{180.0f, 140.0f}, {-2.5f, -3.0f}, 0.0f});
    m_targets.push_back({{110.0f, 125.0f}, { 3.5f, -1.0f}, 0.0f});
    m_targets.push_back({{160.0f,  45.0f}, { 1.5f,  3.0f}, 0.0f});
    m_targets.push_back({{225.0f, 120.0f}, {-4.0f, -2.0f}, 0.0f});
    m_targets.push_back({{140.0f, 160.0f}, { 2.0f, -2.5f}, 0.0f});
}

void radar_sweep_effect::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    reset_targets();
    m_angle = euler::radian <float>(0.0f);
    m_sweep_speed = 2.0f;
    reset_time();
    m_show_grid = true;
}

void radar_sweep_effect::step(float delta, const neutrino::input_snapshot& in) {
    m_angle = euler::wrap_positive(m_angle + euler::radian <float>(m_sweep_speed * delta));

    if (in.pressed(neutrino::key::space)) {
        reset_targets();
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    if (in.pressed(neutrino::key::m)) {
        m_show_grid = !m_show_grid;
    }

    m_sweep_speed = euler::clamp(
        m_sweep_speed + 2.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.5f, 6.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // The contacts move, and light up as the beam passes them
    const euler::vec2 <float> centre{160.0f, 100.0f};
    constexpr float max_radius = 90.0f;

    for (auto& t : m_targets) {
        t.pos += t.vel * delta;

        // Bounced back at the scope's edge
        const euler::vec2 <float> d = t.pos - centre;
        const float dist = euler::length(d);
        if (dist > max_radius - 4.0f) {
            t.vel = -t.vel;
            t.pos = centre + d / dist * (max_radius - 5.0f);
        }

        // The contact's bearing, in [0, 2π)
        const euler::radian <float> target_angle = euler::wrap_positive(euler::atan2(d.y(), d.x()));

        // Whether the beam is within 0.12 radians of it, either way round
        const euler::radian <float> diff = euler::wrap(m_angle - target_angle);

        if (euler::abs(diff.value()) < 0.12f) {
            t.intensity = 1.0f;
        } else {
            t.intensity = euler::max(0.0f, t.intensity - 0.45f * delta);
        }
    }

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void radar_sweep_effect::draw_frame() {
    constexpr int cx = 160;
    constexpr int cy = 100;
    constexpr int scope_radius = 92;

    // The phosphor's decay: the trail, above 30, dims; the grid, 1 to 30, stays while it shows
    static constexpr auto decay_of = [](bool show_grid) {
        index_table table{};
        for (std::size_t i = 0; i < table.size(); ++i) {
            std::uint8_t p = static_cast <std::uint8_t>(i);
            if (p > 30) {
                p = (p > 33) ? static_cast <std::uint8_t>(p - 3) : 0;
            } else if (p > 0 && !show_grid) {
                p = 0;
            }
            table[i] = p;
        }
        return table;
    };
    static constexpr index_table decayed_with_grid = decay_of(true);
    static constexpr index_table decayed_without_grid = decay_of(false);
    const index_table& decayed = m_show_grid ? decayed_with_grid : decayed_without_grid;
    WITH_PIXELS(canvas(), px) {
        remap_indices(px, decayed);
    }

    // The grid
    if (m_show_grid) {
        // Range rings of radii 30, 60 and 92
        const int ring_radii[] = {30, 60, scope_radius};
        for (int r : ring_radii) {
            constexpr int steps = 180;
            for (int s = 0; s < steps; ++s) {
                const euler::radian <float> a{
                    static_cast <float>(s) * (euler::constants <float>::two_pi / static_cast <float>(steps))};
                const euler::point2 <float> on_ring = euler::point2 <float>::polar(static_cast <float>(r), a);
                const int px = cx + static_cast <int>(on_ring.x);
                const int py = cy + static_cast <int>(on_ring.y);
                // Only over dark pixels, not over the trail
                if (canvas().get_index(px, py) <= 30) {
                    canvas().draw_point(px, py, 18);
                }
            }
        }

        // A dotted cross
        for (int x = cx - scope_radius; x <= cx + scope_radius; x += 2) {
            if (canvas().get_index(x, cy) <= 30) canvas().draw_point(x, cy, 14);
        }
        for (int y = cy - scope_radius; y <= cy + scope_radius; y += 2) {
            if (canvas().get_index(cx, y) <= 30) canvas().draw_point(cx, y, 14);
        }
    }

    // The contacts
    for (const auto& t : m_targets) {
        if (t.intensity > 0.05f) {
            const neutrino::point blip{static_cast <int>(t.pos.x()), static_cast <int>(t.pos.y())};
            const std::uint8_t blip_val = static_cast <std::uint8_t>(200.0f + t.intensity * 55.0f);

            canvas().draw_circle_fill(blip.x, blip.y, 1, blip_val);

            // A line along its heading, the distance of a second and a half
            const euler::vec2 <float> heading = t.vel * 1.5f;
            const neutrino::point head{blip.x + static_cast <int>(heading.x()),
                                       blip.y + static_cast <int>(heading.y())};
            canvas().draw_line(blip, head, static_cast <std::uint8_t>(160.0f * t.intensity));
        }
    }

    // The beam: a ray from the centre to the scope's edge at an angle, each coordinate cut toward
    // the centre
    const neutrino::point scope_centre{cx, cy};
    const auto ray_end = [](euler::radian <float> angle) {
        const euler::point2 <float> end = euler::point2 <float>::polar(static_cast <float>(scope_radius), angle);
        return neutrino::point{cx + static_cast <int>(end.x), cy + static_cast <int>(end.y)};
    };

    canvas().draw_line(scope_centre, ray_end(m_angle), 255);

    // Two dimmer rays just behind it
    canvas().draw_line(scope_centre, ray_end(m_angle - euler::radian <float>(0.035f)), 210);
    canvas().draw_line(scope_centre, ray_end(m_angle - euler::radian <float>(0.070f)), 160);
}

void radar_sweep_effect::draw() {

}

namespace {
const registration card{{
    .number = 20,
    .name = "Radar Scope Sweep",
    .summary = "A radar beam sweeping over blips",
    .original_file = "the gallery's own, after SWEEP.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "x = x_0 + R·cos(ω·t), y = y_0 + R·sin(ω·t); I_{k+1} = max(0, I_k - δ)",
    .description = "A radar beam sweeping round a scope, its trail fading, over range rings and drifting contacts "
                   "that light up as it passes.",
    .controls_hint = "Space: Reset Contacts | C: Phosphor Theme | Up/Down: Sweep Speed | M: Grid Toggle | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <radar_sweep_effect>();
    }}};
} // namespace

} // namespace demoscene
