#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <vector>
#include <algorithm>
#include <cmath>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's 2D Sine Texture Mapper (SINMAP.PAS).
 *
 * Demonstrates:
 * - Real-time 2D grid deformation using compound sinusoidal displacement fields.
 * - Dynamic texture mapping with inverse mesh warping.
 * - Authentic 1994 striped Dutch flag / retro demoscene checkerboard patterns.
 * - Parameterized wave harmonics and amplitude modulation.
 */
class sinmap_effect final : public effect_base {
public:
    sinmap_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void generate_texture_pattern();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    static constexpr int tex_w = 160;
    static constexpr int tex_h = 100;
    std::vector<uint8_t> m_texture;

    float m_time = 0.0f;
    float m_amp_x = 18.0f;
    float m_amp_y = 14.0f;
    float m_freq = 1.0f;
    int m_pattern_mode = 0; // 0 = Dutch Tri-color Flag, 1 = Demoscene Checkerboard, 2 = Concentric Vortex
};

} // namespace

sinmap_effect::sinmap_effect()
    : m_texture(tex_w * tex_h, 0)
{
    reset();
}

void sinmap_effect::init_palette() {
    // 0: Deep backdrop
    m_canvas.set_palette_color(0, neutrino::color(10, 12, 22));

    // 1..32: Red ramp for Dutch Flag (shadow to specular)
    for (int i = 1; i <= 32; ++i) {
        const float t = static_cast<float>(i) / 32.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(100 + t * 155),
                                                   static_cast<uint8_t>(t * 40),
                                                   static_cast<uint8_t>(t * 40)));
    }

    // 33..64: White / Pearl ramp for Dutch Flag
    for (int i = 33; i <= 64; ++i) {
        const float t = static_cast<float>(i - 33) / 31.0f;
        const uint8_t v = static_cast<uint8_t>(130 + t * 125);
        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(v, v, v));
    }

    // 65..96: Cobalt Blue ramp for Dutch Flag
    for (int i = 65; i <= 96; ++i) {
        const float t = static_cast<float>(i - 65) / 31.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(t * 40),
                                                   static_cast<uint8_t>(40 + t * 100),
                                                   static_cast<uint8_t>(120 + t * 135)));
    }

    // 97..128: Cyan / Violet ramp for Checkerboard
    for (int i = 97; i <= 128; ++i) {
        const float t = static_cast<float>(i - 97) / 31.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(40 + t * 80),
                                                   static_cast<uint8_t>(160 + t * 95),
                                                   static_cast<uint8_t>(200 + t * 55)));
    }

    // 129..160: Magenta / Purple ramp for Checkerboard
    for (int i = 129; i <= 160; ++i) {
        const float t = static_cast<float>(i - 129) / 31.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(180 + t * 75),
                                                   static_cast<uint8_t>(20 + t * 40),
                                                   static_cast<uint8_t>(140 + t * 100)));
    }

    // 161..192: Golden Sunburst ramp
    for (int i = 161; i <= 192; ++i) {
        const float t = static_cast<float>(i - 161) / 31.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(200 + t * 55),
                                                   static_cast<uint8_t>(140 + t * 100),
                                                   static_cast<uint8_t>(20 + t * 40)));
    }
}

void sinmap_effect::generate_texture_pattern() {
    for (int y = 0; y < tex_h; ++y) {
        for (int x = 0; x < tex_w; ++x) {
            const size_t idx = static_cast<size_t>(y * tex_w + x);

            switch (m_pattern_mode) {
            case 0: {
                // Authentic 1994 Dutch Flag: Red, White, Blue horizontal tri-band
                if (y < tex_h / 3) {
                    m_texture[idx] = 16; // Red band base
                } else if (y < (2 * tex_h) / 3) {
                    m_texture[idx] = 48; // White band base
                } else {
                    m_texture[idx] = 80; // Blue band base
                }
                break;
            }
            case 1: {
                // Demoscene Cyan / Purple Checkerboard
                const bool check = (((x / 16) ^ (y / 16)) & 1) != 0;
                m_texture[idx] = check ? 112 : 144;
                break;
            }
            case 2: {
                // Concentric Ripple Bullseye Rings
                const float dx = static_cast<float>(x - tex_w / 2);
                const float dy = static_cast<float>(y - tex_h / 2);
                const float r = std::sqrt(dx * dx + dy * dy);
                const bool ring = (static_cast<int>(r / 8.0f) & 1) != 0;
                m_texture[idx] = ring ? 176 : 112;
                break;
            }
            default:
                break;
            }
        }
    }
}

void sinmap_effect::reset() {
    init_palette();
    generate_texture_pattern();
    m_time = 0.0f;
    m_amp_x = 18.0f;
    m_amp_y = 14.0f;
    m_freq = 1.0f;
}

void sinmap_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    // Interactive Amplitude Controls
    if (in.held(neutrino::key::up))   m_amp_x = std::min(40.0f, m_amp_x + 15.0f * dt_sec);
    if (in.held(neutrino::key::down)) m_amp_x = std::max(2.0f,  m_amp_x - 15.0f * dt_sec);
    m_amp_y = m_amp_x * 0.75f;

    // Interactive Wave Frequency Controls
    if (in.held(neutrino::key::left))  m_freq = std::max(0.4f, m_freq - 0.6f * dt_sec);
    if (in.held(neutrino::key::right)) m_freq = std::min(2.5f, m_freq + 0.6f * dt_sec);

    // Switch Texture Pattern
    if (in.pressed(neutrino::key::space)) {
        m_pattern_mode = (m_pattern_mode + 1) % 3;
        generate_texture_pattern();
    }

    if (in.pressed(neutrino::key::r)) {
        m_amp_x = 18.0f;
        m_amp_y = 14.0f;
        m_freq = 1.0f;
        m_pattern_mode = 0;
        generate_texture_pattern();
    }
}

void sinmap_effect::render(const neutrino::rect& viewport) {
    m_canvas.clear(0);

    constexpr int screen_center_x = screen_width / 2;
    constexpr int screen_center_y = screen_height / 2;

    const int offset_x = screen_center_x - tex_w / 2;
    const int offset_y = screen_center_y - tex_h / 2;

    // Inverse mapping: For each screen pixel inside bounding area,
    // evaluate the sinusoidal displacement field and sample the texture.
    WITH_PIXELS(m_canvas, px) {
        for (int sy = 0; sy < screen_height; ++sy) {
            const auto row = px.row(sy);
            const float fsy = static_cast<float>(sy);

            for (int sx = 0; sx < screen_width; ++sx) {
                const float fsx = static_cast<float>(sx);

                // Compound sinusoidal 2D displacement
                const float wave1 = std::sin(fsy * 0.045f * m_freq + m_time * 2.8f);
                const float wave2 = std::cos(fsx * 0.040f * m_freq - m_time * 2.2f);
                const float wave3 = std::sin((fsx + fsy) * 0.025f * m_freq + m_time * 1.5f);

                const float dx = m_amp_x * wave1 + (m_amp_x * 0.35f) * wave2;
                const float dy = m_amp_y * wave2 + (m_amp_y * 0.30f) * wave3;

                // Map screen coords back to texture coords (u, v)
                const int u = static_cast<int>(fsx - static_cast<float>(offset_x) - dx);
                const int v = static_cast<int>(fsy - static_cast<float>(offset_y) - dy);

                if (u >= 0 && u < tex_w && v >= 0 && v < tex_h) {
                    const uint8_t base_color = m_texture[static_cast<size_t>(v * tex_w + u)];

                    // Calculate surface normal / silk specular highlight from wave derivative
                    const float slope = std::cos(fsy * 0.045f * m_freq + m_time * 2.8f);
                    const int shade_offset = static_cast<int>(slope * 12.0f);

                    const uint8_t final_color = static_cast<uint8_t>(
                        std::clamp(static_cast<int>(base_color) + shade_offset, 1, 255)
                    );

                    row[static_cast<size_t>(sx)] = final_color;
                }
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 12,
    .name = "Sinusoidal Mesh Warp",
    .original_file = "SINMAP.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "x' = x + Ax · sin(ky·y + ωt); y' = y + Ay · cos(kx·x - ωt)",
    .description = "Real-time 2D procedural texture mesh deformation with compound sinusoidal ripples.",
    .controls_hint = "Up/Down: Amplitude | Left/Right: Frequency | Space: Pattern | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<sinmap_effect>();
    }}};
} // namespace

} // namespace demoscene
