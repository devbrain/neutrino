#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector.hh>
#include <algorithm>
#include <cmath>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's 3D Dot Matrix Fields (DOTS1.PAS /
 *        DOTS2.PAS).
 *
 * Demonstrates:
 * - 800+ particle mathematical vector field evaluated with multi-harmonic sine waves.
 * - Multi-axis quaternion 3D rotation via euler::quaternion<float>.
 * - Depth-cued 1/z perspective scaling and color gradient mapping.
 * - Simulated phosphor persistence and ghost particle trails.
 */
class dots_wave_effect final : public effect_base {
public:
    dots_wave_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the phosphor's decay and the dots.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    [[nodiscard]] euler::vec3<float> compute_dot_position(int index, float t) const;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    static constexpr int num_dots = 850;
    static constexpr int grid_dots = 9 * 9 * 9;   // the cube grid's points

    euler::quaternion<float> m_orientation;
    euler::vec3<float> m_angular_velocity{0.4f, 0.7f, 0.2f};
    float m_zoom = 220.0f;
    float m_time = 0.0f;

    int m_pattern_mode = 0;   // 0 = Undulating Ribbon Wave, 1 = Rotating Torus Ring, 2 = 3D Cube Matrix Grid
    int m_color_theme = 0;    // 0 = Cyan/Ice Blue, 1 = Synthwave Magenta/Purple, 2 = Emerald Green
};

} // namespace

dots_wave_effect::dots_wave_effect() {
    reset();
}

void dots_wave_effect::init_palette() {
    m_canvas.set_palette_color(0, neutrino::color(6, 8, 16)); // Deep space background

    switch (m_color_theme) {
    case 0: {
        // Ice Cyan / Electric Blue:
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                r = static_cast<uint8_t>(u * 20);
                g = static_cast<uint8_t>(30 + u * 170);
                b = static_cast<uint8_t>(60 + u * 195);
            } else {
                const float u = (t - 0.6f) / 0.4f;
                r = static_cast<uint8_t>(20 + u * 235);
                g = static_cast<uint8_t>(200 + u * 55);
                b = 255;
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    case 1: {
        // Synthwave Hot Pink / Magenta:
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                r = static_cast<uint8_t>(50 + u * 190);
                g = static_cast<uint8_t>(u * 20);
                b = static_cast<uint8_t>(60 + u * 140);
            } else {
                const float u = (t - 0.6f) / 0.4f;
                r = 255;
                g = static_cast<uint8_t>(20 + u * 235);
                b = static_cast<uint8_t>(200 + u * 55);
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    case 2: {
        // Matrix Emerald Green:
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            uint8_t r = 0, g = 0, b = 0;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                r = static_cast<uint8_t>(u * 30);
                g = static_cast<uint8_t>(40 + u * 200);
                b = static_cast<uint8_t>(u * 40);
            } else {
                const float u = (t - 0.6f) / 0.4f;
                r = static_cast<uint8_t>(30 + u * 225);
                g = 255;
                b = static_cast<uint8_t>(40 + u * 215);
            }
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
        }
        break;
    }
    default:
        break;
    }
}

void dots_wave_effect::reset() {
    m_color_theme = 0;
    init_palette();
    m_canvas.clear(0);
    m_orientation = euler::quaternion<float>::identity();
    m_angular_velocity = euler::vec3<float>{0.4f, 0.7f, 0.2f};
    m_zoom = 220.0f;
    m_time = 0.0f;
    m_pattern_mode = 0;
}

euler::vec3<float> dots_wave_effect::compute_dot_position(int index, float t) const {
    switch (m_pattern_mode) {
    case 0: {
        // Undulating Multi-Harmonic Ribbon Wave (DOTS1.PAS / DOTS2.PAS)
        const float u = static_cast<float>(index) * 0.018f;
        const float x = 85.0f * std::sin(u * 1.6f + t * 2.2f) + 30.0f * std::cos(u * 2.8f - t * 1.4f);
        const float y = 60.0f * std::sin(u * 2.1f - t * 1.8f) + 25.0f * std::sin(u * 3.5f + t * 2.5f);
        const float z = 60.0f * std::cos(u * 1.8f + t * 1.6f);
        return euler::vec3<float>{x, y, z};
    }
    case 1: {
        // Rotating Torus Ring Vortex
        const float u = static_cast<float>(index) * 0.038f;
        const float v = u * 3.0f + t * 2.2f;
        const float r = 55.0f + 22.0f * std::cos(v);
        const float x = r * std::cos(u);
        const float y = r * std::sin(u);
        const float z = 25.0f * std::sin(v);
        return euler::vec3<float>{x, y, z};
    }
    case 2: {
        // 3D Cube Matrix Grid (9x9x9 = 729 points with spherical wave ripple)
        const int ix = (index % 9) - 4;
        const int iy = ((index / 9) % 9) - 4;
        const int iz = (index / 81) - 4;

        const float dx = static_cast<float>(ix) * 14.0f;
        const float dy = static_cast<float>(iy) * 14.0f;
        const float dz = static_cast<float>(iz) * 14.0f;

        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float wave = std::sin(dist * 0.09f - t * 3.5f) * 12.0f;
        const float inv_d = (dist > 1e-4f) ? (1.0f / dist) : 0.0f;

        return euler::vec3<float>{
            dx + dx * inv_d * wave,
            dy + dy * inv_d * wave,
            dz + dz * inv_d * wave
        };
    }
    default:
        return euler::vec3<float>{0.0f, 0.0f, 0.0f};
    }
}

void dots_wave_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    // Switch Pattern
    if (in.pressed(neutrino::key::space)) {
        m_pattern_mode = (m_pattern_mode + 1) % 3;
        m_canvas.clear(0);
    }

    // Switch Color Theme
    if (in.pressed(neutrino::key::c)) {
        m_color_theme = (m_color_theme + 1) % 3;
        init_palette();
    }

    // Zoom Controls
    if (in.held(neutrino::key::w)) m_zoom = std::min(400.0f, m_zoom + 100.0f * dt_sec);
    if (in.held(neutrino::key::s)) m_zoom = std::max(100.0f, m_zoom - 100.0f * dt_sec);

    // Interactive Manual Rotation Bias
    if (in.held(neutrino::key::left))  m_angular_velocity[1] -= 2.0f * dt_sec;
    if (in.held(neutrino::key::right)) m_angular_velocity[1] += 2.0f * dt_sec;
    if (in.held(neutrino::key::up))    m_angular_velocity[0] -= 2.0f * dt_sec;
    if (in.held(neutrino::key::down))  m_angular_velocity[0] += 2.0f * dt_sec;

    if (in.pressed(neutrino::key::r)) {
        reset();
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

void dots_wave_effect::draw_frame() {
    constexpr float camera_z = 200.0f;

    // 1. Phosphor decay across existing canvas buffer
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < px.height(); ++y) {
            for (uint8_t& v : px.row(y)) {
                if (v > 0) {
                    v = (v > 4) ? (v - 4) : 0;
                }
            }
        }
    }

    // 2. Evaluate and plot the dots with depth-cued color and perspective scaling
    const int dots = m_pattern_mode == 2 ? grid_dots : num_dots;
    for (int i = 0; i < dots; ++i) {
        const euler::vec3<float> local_pos = compute_dot_position(i, m_time);
        const euler::vec3<float> rot_pos = m_orientation.rotate(local_pos);

        const float pz = rot_pos.z() + camera_z;
        if (pz <= 1.0f) continue;
        const float inv_z = m_zoom / pz;

        const int sx = 160 + static_cast<int>(rot_pos.x() * inv_z);
        const int sy = 100 + static_cast<int>(rot_pos.y() * inv_z);

        // Depth cueing: Closer dots are brighter and larger
        const int color_val = std::clamp(static_cast<int>(180.0f + (rot_pos.z() * 1.1f)), 40, 255);
        const uint8_t color_idx = static_cast<uint8_t>(color_val);

        m_canvas.draw_point(sx, sy, color_idx);

        if (pz < 170.0f) {
            // Near plane magnification: two dimmer neighbour pixels as a soft halo
            m_canvas.draw_point(sx + 1, sy, static_cast<uint8_t>(color_idx * 0.75f));
            m_canvas.draw_point(sx, sy + 1, static_cast<uint8_t>(color_idx * 0.75f));
        }
    }
}

void dots_wave_effect::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 16,
    .name = "Sine Wave Dot Matrix",
    .original_file = "DOTS1.PAS & DOTS2.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "P_i(t) = q · (x(i,t), y(i,t), z(i,t)) · q⁻¹; x,y,z = Σ A_k · sin(ω_k i ± t)",
    .description = "Classic 3D undulating vector dot matrix with multi-harmonic waves and phosphor trails.",
    .controls_hint = "Arrows: Rotate | W/S: Zoom | Space: Pattern (Ribbon, Torus, Cube Matrix) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<dots_wave_effect>();
    }}};
} // namespace

} // namespace demoscene
