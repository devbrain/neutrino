#include "julias.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/complex/complex.hh>
#include <euler/coordinates/point2.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>

#include <cstdint>
#include <memory>
#include <string_view>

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
class julia_effect final : public canvas_effect {
public:
    julia_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z_{n+1} = z_n^2 + c; z, c ∈ ℂ; euler::complex<float>; |z|² ≤ 4";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "FRACTAL3: real-time complex plane Julia set with dynamic orbit morphing, exponential zoom, and palette "
               "cycling.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    euler::vec2 <float> m_center{0.0f, 0.0f}; // the point of the plane at the screen's centre
    float m_zoom = 1.0f;

    // Complex parameter c = cr + i * ci
    euler::complex <float> m_c{-0.7f, 0.27015f};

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
    canvas().set_palette_color(0, neutrino::color(8, 6, 18));

    // 1..255: Multi-band psychedelic electric palette, a 3-cycle color wave, the channels a third of a turn apart
    set_palette_curve(canvas(), 1, 255, sine_rainbow{3.0f, 127.5f, 127.5f});
}

void julia_effect::reset() {
    m_center = euler::vec2 <float>{0.0f, 0.0f};
    m_zoom = 1.0f;
    m_c = euler::complex <float>{-0.7f, 0.27015f};
    m_animating_c = true;
    m_orbit_time = 0.0f;
    m_palette_timer = 0.0f;
    init_palette();
}

void julia_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Continuous parameter morphing orbit; its clock is read at rates 1 and 1.3, which repeat
    // together after 20π, so it wraps by that
    if (m_animating_c) {
        m_orbit_time = euler::mod(m_orbit_time + delta * 0.5f, 10.0f * euler::constants <float>::two_pi);
        constexpr orbit_params c_path{.x = {.centre = -0.8f, .amplitude = 0.16f, .shape = wave::cosine},
                                      .y = {.centre = 0.156f, .amplitude = 0.14f, .rate = 1.3f}};
        const euler::point2 <float> c = orbit(m_orbit_time, c_path);
        m_c = euler::complex <float>{c.x, c.y};
    }

    // Interactive panning
    const float pan_step = (0.8f / m_zoom) * delta;
    m_center += pan_step * held_arrows(in);

    // Interactive zooming
    if (in.held(neutrino::key::w)) m_zoom *= (1.0f + 1.5f * delta);
    if (in.held(neutrino::key::s)) m_zoom /= (1.0f + 1.5f * delta);

    // Toggle continuous orbit animation
    if (in.pressed(neutrino::key::o)) {
        m_animating_c = !m_animating_c;
    }

    // Classic Julia seed presets
    if (in.pressed(neutrino::key::num_1)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.7f, 0.27015f}; // Feathery Frost Dendrite
    }
    if (in.pressed(neutrino::key::num_2)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.4f, 0.6f};     // Douady's Classic Rabbit
    }
    if (in.pressed(neutrino::key::num_3)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.8f, 0.156f};   // Dragon & Cauliflower
    }
    if (in.pressed(neutrino::key::num_4)) {
        m_animating_c = false;
        m_c = euler::complex <float>{0.285f, 0.01f};    // San Marco Cathedral
    }

    // Rotate palette in-place for fluid motion
    // 50 steps a second, whatever the tick
    m_palette_timer += delta;
    while (m_palette_timer >= 0.02f) {
        canvas().cycle_palette(1, 254, -1);
        m_palette_timer -= 0.02f;
    }
}

void julia_effect::draw() {
    constexpr float aspect = static_cast <float>(screen_width) / static_cast <float>(screen_height);
    const float base_scale = 1.5f / (100.0f * m_zoom);
    const euler::vec2 <float> step{base_scale * aspect, base_scale}; // the plane across a pixel
    const euler::vec2 <float> screen_centre{160.0f, 100.0f};

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [&](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> start =
                m_center + (euler::vec2 <float>{static_cast <float>(x), static_cast <float>(y)} - screen_centre) * step;

            euler::complex <float> z{start.x(), start.y()};
            int iter = 0;

            // Julia iteration loop: z_{n+1} = z_n^2 + c using euler::complex
            while (iter < max_iterations && z.norm() <= 4.0f) {
                z = z * z + m_c;
                ++iter;
            }

            if (iter >= max_iterations) {
                return 0; // Interior
            }
            // Map escape iteration count to dynamic palette index
            return static_cast <std::uint8_t>(1 + (iter * 253 / max_iterations));
        });
    }
}

std::unique_ptr <effect_base> make_realtime_julia() {
    return std::make_unique <julia_effect>();
}

} // namespace demoscene
