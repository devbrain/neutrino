#include "lissajous.hh"
#include "../../screen/display.hh"
#include "../../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector.hh>
#include <algorithm>
#include <cmath>

#include <string_view>

#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's Lissajous Phosphor Trails (FADEPLOT.PAS).
 *
 * Demonstrates:
 * - High-harmonic 3D Lissajous knot trajectories and parametric space curves.
 * - Multi-axis orientation control using euler::quaternion<float>.
 * - Simulated CRT phosphor persistence and decay via in-place framebuffer fading.
 * - Multiple iconic retro phosphor color schemes (P1 Green, P3 Amber, Cyan).
 */
class fadeplot_effect final : public effect_base {
public:
    fadeplot_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x(t)=Ax·sin(ωx·t+φ); y(t)=Ay·sin(ωy·t); z(t)=Az·cos(ωz·t); P(t) ← P(t) - decay";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "FADEPLOT: 3D Lissajous curves and topological knots with decaying CRT phosphor persistence trails.";
    }

private:
    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the decay and the curve's dots.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    [[nodiscard]] euler::vec3<float> evaluate_curve(float t) const;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    euler::quaternion<float> m_orientation;
    euler::vec3<float> m_angular_velocity{0.4f, 0.7f, 0.2f};
    float m_zoom = 220.0f;
    float m_time = 0.0f;

    int m_curve_mode = 0;    // 0 = Trefoil Knot, 1 = 3:4:5 Lissajous Ribbon, 2 = Torus Knot, 3 = Figure-8
    int m_phosphor_theme = 0;// 0 = P1 Classic Green CRT, 1 = P3 Amber CRT, 2 = Cyberpunk Cyan/Violet
    int m_decay_rate = 3;    // Decay intensity per frame
};

} // namespace

fadeplot_effect::fadeplot_effect() {
    reset();
}

void fadeplot_effect::init_palette() {
    m_canvas.set_palette_color(0, neutrino::color(4, 6, 12)); // CRT screen glass dark background

    switch (m_phosphor_theme) {
    case 0: {
        // P1 Classic Green CRT Phosphor:
        // Deep forest green -> Electric neon lime -> Pure white
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.65f) {
                const float u = t / 0.65f;
                r = static_cast<uint8_t>(u * 40);
                g = static_cast<uint8_t>(20 + u * 235);
                b = static_cast<uint8_t>(u * 30);
            } else {
                const float u = (t - 0.65f) / 0.35f;
                r = static_cast<uint8_t>(40 + u * 215);
                g = 255;
                b = static_cast<uint8_t>(30 + u * 225);
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    case 1: {
        // P3 Retro Amber CRT Phosphor:
        // Deep mahogany -> Glowing warm amber -> Incandescent white
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.65f) {
                const float u = t / 0.65f;
                r = static_cast<uint8_t>(40 + u * 215);
                g = static_cast<uint8_t>(10 + u * 150);
                b = static_cast<uint8_t>(u * 15);
            } else {
                const float u = (t - 0.65f) / 0.35f;
                r = 255;
                g = static_cast<uint8_t>(160 + u * 95);
                b = static_cast<uint8_t>(15 + u * 240);
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    case 2: {
        // Cyberpunk Ice Cyan Phosphor:
        // Deep indigo -> Electric cyan -> Blinding white
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.65f) {
                const float u = t / 0.65f;
                r = static_cast<uint8_t>(u * 20);
                g = static_cast<uint8_t>(20 + u * 200);
                b = static_cast<uint8_t>(40 + u * 215);
            } else {
                const float u = (t - 0.65f) / 0.35f;
                r = static_cast<uint8_t>(20 + u * 235);
                g = static_cast<uint8_t>(220 + u * 35);
                b = 255;
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    default:
        break;
    }
}

void fadeplot_effect::reset() {
    init_palette();
    m_canvas.clear(0);
    m_orientation = euler::quaternion<float>::identity();
    m_angular_velocity = euler::vec3<float>{0.4f, 0.7f, 0.2f};
    m_zoom = 220.0f;
    m_time = 0.0f;
    m_curve_mode = 0;
    m_phosphor_theme = 0;
    m_decay_rate = 3;
}

euler::vec3<float> fadeplot_effect::evaluate_curve(float t) const {
    switch (m_curve_mode) {
    case 0: {
        // Trefoil Knot
        const float x = 25.0f * (std::sin(t) + 2.0f * std::sin(2.0f * t));
        const float y = 25.0f * (std::cos(t) - 2.0f * std::cos(2.0f * t));
        const float z = 25.0f * (-std::sin(3.0f * t));
        return euler::vec3<float>{x, y, z};
    }
    case 1: {
        // 3:4:5 Harmonic Lissajous Knot
        const float x = 65.0f * std::sin(3.0f * t);
        const float y = 60.0f * std::sin(4.0f * t + 0.7f);
        const float z = 60.0f * std::cos(5.0f * t + 1.2f);
        return euler::vec3<float>{x, y, z};
    }
    case 2: {
        // Torus Knot (p = 3, q = 5)
        const float r = 48.0f + 20.0f * std::cos(5.0f * t);
        const float x = r * std::cos(3.0f * t);
        const float y = r * std::sin(3.0f * t);
        const float z = 24.0f * std::sin(5.0f * t);
        return euler::vec3<float>{x, y, z};
    }
    case 3: {
        // 3D Lemniscate of Gerono (Figure-8)
        const float x = 65.0f * std::cos(t);
        const float y = 65.0f * std::sin(t) * std::cos(t);
        const float z = 40.0f * std::sin(2.0f * t);
        return euler::vec3<float>{x, y, z};
    }
    default:
        return euler::vec3<float>{0.0f, 0.0f, 0.0f};
    }
}

void fadeplot_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec * 1.5f;

    // Switch Knot Curve
    if (in.pressed(neutrino::key::k)) {
        m_curve_mode = (m_curve_mode + 1) % 4;
        m_canvas.clear(0);
    }

    // Switch Phosphor Theme
    if (in.pressed(neutrino::key::c)) {
        m_phosphor_theme = (m_phosphor_theme + 1) % 3;
        init_palette();
    }

    // Decay rate (persistence length)
    if (in.pressed(neutrino::key::up))   m_decay_rate = std::max(1, m_decay_rate - 1);
    if (in.pressed(neutrino::key::down)) m_decay_rate = std::min(8, m_decay_rate + 1);

    // Zoom Controls
    if (in.held(neutrino::key::w)) m_zoom = std::min(400.0f, m_zoom + 100.0f * dt_sec);
    if (in.held(neutrino::key::s)) m_zoom = std::max(100.0f, m_zoom - 100.0f * dt_sec);

    // Interactive Manual Rotation Bias
    if (in.held(neutrino::key::left))  m_angular_velocity[1] -= 2.0f * dt_sec;
    if (in.held(neutrino::key::right)) m_angular_velocity[1] += 2.0f * dt_sec;

    if (in.pressed(neutrino::key::r)) {
        m_orientation = euler::quaternion<float>::identity();
        m_angular_velocity = euler::vec3<float>{0.4f, 0.7f, 0.2f};
        m_zoom = 220.0f;
        m_decay_rate = 3;
        m_curve_mode = 0;
        m_canvas.clear(0);
    }

    // Increment 3D rotation using euler::quaternion
    const float speed = m_angular_velocity.length();
    if (speed > 1e-4f) {
        const euler::vec3<float> axis = m_angular_velocity.normalized();
        const euler::radian<float> angle_delta = euler::radian<float>(speed * dt_sec);
        const euler::quaternion<float> delta_rot = euler::quaternion<float>::from_axis_angle(axis, angle_delta);
        m_orientation = (delta_rot * m_orientation).normalized();
    }

    for (int i = m_frames.advance(dt); i > 0; --i) {
        draw_frame();
    }
}

void fadeplot_effect::draw_frame() {
    constexpr float camera_z = 200.0f;

    // 1. Simulate CRT phosphor decay across existing pixels
    const uint8_t decay = static_cast<uint8_t>(m_decay_rate);

    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < px.height(); ++y) {
            for (uint8_t& p : px.row(y)) {
                if (p > 0) {
                    p = (p > decay) ? (p - decay) : 0;
                }
            }
        }
    }

    // 2. Plot new incandescent particle trail along the parametric space curve
    constexpr int sample_steps = 160;
    constexpr float step_dt = 0.007f;

    for (int i = 0; i < sample_steps; ++i) {
        const float t = m_time + static_cast<float>(i) * step_dt;
        const euler::vec3<float> local_pos = evaluate_curve(t);

        // 3D Quaternion rotation
        const euler::vec3<float> rot_pos = m_orientation.rotate(local_pos);

        // Perspective divide
        const float pz = rot_pos.z() + camera_z;
        if (pz <= 1.0f) continue;
        const float inv_z = m_zoom / pz;

        const int sx = 160 + static_cast<int>(rot_pos.x() * inv_z);
        const int sy = 100 + static_cast<int>(rot_pos.y() * inv_z);

        // Plot glowing core and soft halo
        m_canvas.draw_point(sx, sy, 255); // Blinding specular tip
        m_canvas.draw_point(sx + 1, sy, 230);
        m_canvas.draw_point(sx - 1, sy, 230);
        m_canvas.draw_point(sx, sy + 1, 230);
        m_canvas.draw_point(sx, sy - 1, 230);
    }
}

void fadeplot_effect::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

std::unique_ptr <effect_base> make_phosphor_lissajous() {
    return std::make_unique <fadeplot_effect>();
}

} // namespace demoscene
