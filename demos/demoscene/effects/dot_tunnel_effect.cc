#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <numbers>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief 3D Concentric Ring Dot Tunnel Fly-Through.
 *
 * Origin: dottunnel.cpp & dottunnel2.cpp by Johan Gardhage (Demoresearch).
 *
 * Demonstrates:
 * - 48 concentric circular rings of glowing dots receding into deep perspective.
 * - Continuous forward flight camera with seamless ring recycling.
 * - Compound harmonic Lissajous camera sway and spiral twist.
 * - Depth-cued perspective particle splatting and dynamic color banking.
 */
class dot_tunnel_effect final : public effect_base {
public:
    dot_tunnel_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    static constexpr int num_rings = 48;
    static constexpr int dots_per_ring = 64;

    void init_palette();
    void init_ring_coords();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::array<float, dots_per_ring> m_cos_table{};
    std::array<float, dots_per_ring> m_sin_table{};

    int m_theme = 0; // 0=Cyber Neon, 1=Emerald Matrix, 2=Solar Amber, 3=Deep Space Ice
    bool m_spiral_twist = true;

    float m_flight_z = 0.0f;
    float m_flight_speed = 28.0f;
    float m_sway_amp = 1.0f;
    float m_time = 0.0f;
};

} // namespace

dot_tunnel_effect::dot_tunnel_effect() {
    init_palette();
    init_ring_coords();
    reset();
}

void dot_tunnel_effect::init_ring_coords() {
    constexpr float pi2 = static_cast<float>(std::numbers::pi) * 2.0f;
    for (int j = 0; j < dots_per_ring; ++j) {
        const float theta = (static_cast<float>(j) / static_cast<float>(dots_per_ring)) * pi2;
        m_cos_table[static_cast<size_t>(j)] = std::cos(theta);
        m_sin_table[static_cast<size_t>(j)] = std::sin(theta);
    }
}

void dot_tunnel_effect::init_palette() {
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0)); // Black

    switch (m_theme) {
    case 0: { // Cyber Neon (Navy -> Cyan -> Magenta -> White)
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            if (t < 0.5f) {
                const float u = t / 0.5f;
                m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                           neutrino::color(static_cast<uint8_t>(u * 40.0f),
                                                           static_cast<uint8_t>(40.0f + u * 180.0f),
                                                           static_cast<uint8_t>(120.0f + u * 135.0f)));
            } else {
                const float u = (t - 0.5f) / 0.5f;
                m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                           neutrino::color(static_cast<uint8_t>(40.0f + u * 215.0f),
                                                           static_cast<uint8_t>(220.0f + u * 35.0f),
                                                           255));
            }
        }
        break;
    }
    case 1: { // Emerald Matrix (Deep forest to neon mint green)
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                       neutrino::color(static_cast<uint8_t>(t * t * 140.0f),
                                                       static_cast<uint8_t>(30.0f + t * 225.0f),
                                                       static_cast<uint8_t>(t * 120.0f)));
        }
        break;
    }
    case 2: { // Solar Amber / Magma Core
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                       neutrino::color(static_cast<uint8_t>(std::min(255.0f, t * 300.0f)),
                                                       static_cast<uint8_t>(t * t * 220.0f),
                                                       static_cast<uint8_t>(t * t * t * 100.0f)));
        }
        break;
    }
    case 3: { // Deep Space Ice (Pale Blue to Diamond White)
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                       neutrino::color(static_cast<uint8_t>(80.0f + t * 175.0f),
                                                       static_cast<uint8_t>(120.0f + t * 135.0f),
                                                       static_cast<uint8_t>(std::min(255.0f, 160.0f + t * 100.0f))));
        }
        break;
    }
    }
}

void dot_tunnel_effect::reset() {
    m_canvas.clear(0);
    init_palette();
    m_flight_z = 0.0f;
    m_flight_speed = 28.0f;
    m_sway_amp = 1.0f;
    m_time = 0.0f;
}

void dot_tunnel_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    if (in.pressed(neutrino::key::space)) {
        m_theme = (m_theme + 1) % 4;
        init_palette();
    }

    if (in.pressed(neutrino::key::t)) {
        m_spiral_twist = !m_spiral_twist;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.held(neutrino::key::equals) || in.held(neutrino::key::kp_plus)) {
        m_flight_speed = std::min(80.0f, m_flight_speed + 25.0f * dt_sec);
    }
    if (in.held(neutrino::key::minus) || in.held(neutrino::key::kp_minus)) {
        m_flight_speed = std::max(5.0f, m_flight_speed - 25.0f * dt_sec);
    }

    if (in.held(neutrino::key::up))   m_sway_amp = std::min(2.5f, m_sway_amp + 1.0f * dt_sec);
    if (in.held(neutrino::key::down)) m_sway_amp = std::max(0.0f, m_sway_amp - 1.0f * dt_sec);

    m_flight_z += m_flight_speed * dt_sec;
}

void dot_tunnel_effect::render(const neutrino::rect& viewport) {
    m_canvas.clear(0);
    WITH_PIXELS(m_canvas, px) {
        constexpr float ring_spacing = 6.0f;
        constexpr float total_depth = static_cast<float>(num_rings) * ring_spacing;
        constexpr float tunnel_radius = 85.0f;
        constexpr float fov_scale = 165.0f;

        // The rings' depths, which the flight wraps round the tunnel's length, the farthest first
        std::array<float, num_rings> back_to_front{};
        for (int ring_idx = 0; ring_idx < num_rings; ++ring_idx) {
            const float base_z = static_cast<float>(ring_idx) * ring_spacing;
            float z = std::fmod(base_z - m_flight_z, total_depth);
            if (z < 0.0f) z += total_depth;
            back_to_front[static_cast<size_t>(ring_idx)] = z;
        }
        std::sort(back_to_front.begin(), back_to_front.end(), std::greater<>());

        // Render rings from back to front (Painter's algorithm)
        for (const float z : back_to_front) {
            if (z < 3.5f) continue; // Skip rings behind or clipping camera

            // Compound Lissajous camera sway along tunnel depth
            const float sway_x = std::sin(z * 0.022f + m_time * 2.2f) * 48.0f * m_sway_amp;
            const float sway_y = std::cos(z * 0.018f - m_time * 1.8f) * 36.0f * m_sway_amp;

            // Spiral rotation angle per ring
            const float twist = m_spiral_twist ? (z * 0.035f + m_time * 1.5f) : 0.0f;
            const float cos_twist = std::cos(twist);
            const float sin_twist = std::sin(twist);

            const float inv_z = fov_scale / z;
            const float depth_ratio = std::clamp((total_depth - z) / total_depth, 0.0f, 1.0f);
            const uint8_t dot_color = static_cast<uint8_t>(20.0f + depth_ratio * 235.0f);

            for (int j = 0; j < dots_per_ring; ++j) {
                const float unrot_x = m_cos_table[static_cast<size_t>(j)];
                const float unrot_y = m_sin_table[static_cast<size_t>(j)];

                const float rot_x = unrot_x * cos_twist - unrot_y * sin_twist;
                const float rot_y = unrot_x * sin_twist + unrot_y * cos_twist;

                const float world_x = rot_x * tunnel_radius + sway_x;
                const float world_y = rot_y * tunnel_radius + sway_y;

                const int sx = 160 + static_cast<int>(world_x * inv_z);
                const int sy = 100 + static_cast<int>(world_y * inv_z);

                if (sx >= 0 && sx < screen_width && sy >= 0 && sy < screen_height) {
                    px.row(sy)[static_cast<size_t>(sx)] = dot_color;

                    // Close particles get drawn larger (2x2)
                    if (z < 32.0f) {
                        if (sx + 1 < screen_width) px.row(sy)[static_cast<size_t>(sx + 1)] = dot_color;
                        if (sy + 1 < screen_height) px.row(sy + 1)[static_cast<size_t>(sx)] = dot_color;
                        if (sx + 1 < screen_width && sy + 1 < screen_height) {
                            px.row(sy + 1)[static_cast<size_t>(sx + 1)] = dot_color;
                        }
                    }
                }
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 45,
    .name = "3D Concentric Ring Dot Tunnel",
    .original_file = "dottunnel.cpp (Johan Gardhage)",
    .author = "Johan Gardhage",
    .math_formula = "x_s = x_c + (R·cos θ + x_sway) / z_i; y_s = y_c + (R·sin θ + y_sway) / z_i",
    .description = "Endless perspective flight through 48 glowing concentric particle rings with Lissajous tunnel "
                   "sway.",
    .controls_hint = "Space: Color Theme | T: Spiral Twist | Up/Down: Sway | +/-: Flight Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<dot_tunnel_effect>();
    }}};
} // namespace

} // namespace demoscene
