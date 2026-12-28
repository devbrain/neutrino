#include "effect_base.hh"
#include "../screen.hh"
#include "../effects.hh"

#include <euler/complex/complex.hh>
#include <string_view>
#include <vector>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's Julia Fractal (FRACTAL3.PAS / FRACZOOM.PAS).
 *
 * Demonstrates:
 * - Real-time complex dynamics z_{n+1} = z_n^2 + c using euler::complex<float>.
 * - Interactive complex plane panning and smooth exponential zooming.
 * - Dynamic parameter morphing c(t) generating hypnotic continuous geometric transformations.
 * - In-place VGA DAC palette cycling for zero-overhead animation.
 */
class julia_effect final : public effect_base {
public:
    julia_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    float m_center_x = 0.0f;
    float m_center_y = 0.0f;
    float m_zoom = 1.0f;

    // Complex parameter c = cr + i * ci
    euler::complex<float> m_c{-0.7f, 0.27015f};

    bool m_animating_c = true;
    float m_orbit_time = 0.0f;
    float m_palette_timer = 0.0f;

    static constexpr int max_iterations = 48;
};

} // namespace

julia_effect::julia_effect() {
    reset();
}

void julia_effect::init_palette() {
    // 0: Deep space lake inside the Julia set
    m_canvas.set_palette_color(0, neutrino::color(8, 6, 18));

    // 1..255: Multi-band psychedelic electric palette
    constexpr float two_pi = 2.0f * std::numbers::pi_v<float>;
    for (int i = 1; i <= 255; ++i) {
        const float t = static_cast<float>(i - 1) / 254.0f;
        // 3-cycle color wave, the channels a third of a turn apart
        const float phase = t * two_pi * 3.0f;
        const auto channel = [phase](float shift) {
            return static_cast<uint8_t>(std::clamp((std::sin(phase + shift) + 1.0f) * 127.5f, 0.0f, 255.0f));
        };
        const uint8_t r = channel(0.0f);
        const uint8_t g = channel(two_pi / 3.0f);
        const uint8_t b = channel(2.0f * two_pi / 3.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
    }
}

void julia_effect::reset() {
    init_palette();
    m_center_x = 0.0f;
    m_center_y = 0.0f;
    m_zoom = 1.0f;
    m_c = euler::complex<float>{-0.7f, 0.27015f};
    m_animating_c = true;
    m_orbit_time = 0.0f;
    m_palette_timer = 0.0f;
}

void julia_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    // Continuous parameter morphing orbit
    if (m_animating_c) {
        m_orbit_time += dt_sec * 0.5f;
        m_c = euler::complex<float>{
            -0.8f + 0.16f * std::cos(m_orbit_time),
            0.156f + 0.14f * std::sin(m_orbit_time * 1.3f)
        };
    }

    // Interactive panning
    const float pan_step = (0.8f / m_zoom) * dt_sec;
    if (in.held(neutrino::key::left))  m_center_x -= pan_step;
    if (in.held(neutrino::key::right)) m_center_x += pan_step;
    if (in.held(neutrino::key::up))    m_center_y -= pan_step;
    if (in.held(neutrino::key::down))  m_center_y += pan_step;

    // Interactive zooming
    if (in.held(neutrino::key::w)) m_zoom *= (1.0f + 1.5f * dt_sec);
    if (in.held(neutrino::key::s)) m_zoom /= (1.0f + 1.5f * dt_sec);

    // Toggle continuous orbit animation
    if (in.pressed(neutrino::key::space)) {
        m_animating_c = !m_animating_c;
    }

    // Classic Julia seed presets
    if (in.pressed(neutrino::key::num_1)) {
        m_animating_c = false;
        m_c = euler::complex<float>{-0.7f, 0.27015f}; // Feathery Frost Dendrite
    }
    if (in.pressed(neutrino::key::num_2)) {
        m_animating_c = false;
        m_c = euler::complex<float>{-0.4f, 0.6f};     // Douady's Classic Rabbit
    }
    if (in.pressed(neutrino::key::num_3)) {
        m_animating_c = false;
        m_c = euler::complex<float>{-0.8f, 0.156f};   // Dragon & Cauliflower
    }
    if (in.pressed(neutrino::key::num_4)) {
        m_animating_c = false;
        m_c = euler::complex<float>{0.285f, 0.01f};    // San Marco Cathedral
    }

    if (in.pressed(neutrino::key::r)) {
        m_center_x = 0.0f;
        m_center_y = 0.0f;
        m_zoom = 1.0f;
        m_animating_c = true;
        m_orbit_time = 0.0f;
    }

    // Rotate palette in-place for fluid motion
    m_palette_timer += dt_sec;
    if (m_palette_timer >= 0.02f) {
        m_canvas.cycle_palette(1, 254, -1);
        m_palette_timer = 0.0f;
    }
}

void julia_effect::render(const neutrino::rect& viewport) {
    constexpr float aspect = static_cast<float>(screen_width) / static_cast<float>(screen_height);
    const float base_scale = 1.5f / (100.0f * m_zoom);
    const float step_x = base_scale * aspect;
    const float step_y = base_scale;

    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < screen_height; ++y) {
            const float c_im = m_center_y + (static_cast<float>(y) - 100.0f) * step_y;
            const auto row = px.row(y);

            for (int x = 0; x < screen_width; ++x) {
                const float c_re = m_center_x + (static_cast<float>(x) - 160.0f) * step_x;

                euler::complex<float> z{c_re, c_im};
                int iter = 0;

                // Julia iteration loop: z_{n+1} = z_n^2 + c using euler::complex
                while (iter < max_iterations && z.norm() <= 4.0f) {
                    z = z * z + m_c;
                    ++iter;
                }

                if (iter >= max_iterations) {
                    row[static_cast<size_t>(x)] = 0; // Interior
                } else {
                    // Map escape iteration count to dynamic palette index
                    const auto color_idx = static_cast<uint8_t>(1 + (iter * 253 / max_iterations));
                    row[static_cast<size_t>(x)] = color_idx;
                }
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 11,
    .name = "Realtime Julia Fractal",
    .original_file = "FRACTAL3.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "z_{n+1} = z_n^2 + c; z, c ∈ ℂ; euler::complex<float>; |z|² ≤ 4",
    .description = "Real-time complex plane Julia set with dynamic orbit morphing, exponential zoom, and palette "
                   "cycling.",
    .controls_hint = "Arrows: Pan | W/S: Zoom | Space: Morph Orbit | 1..4: Classic Seeds | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<julia_effect>();
    }}};
} // namespace

} // namespace demoscene
