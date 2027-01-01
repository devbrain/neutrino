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
 * @brief A Julia set in real time: each pixel's point z is iterated z → z² + c until it leaves
 *        the circle of radius 2, and the number of steps it took picks its colour.
 *
 * Each frame a pixel's z is centre + (pixel - (160, 100))·s, s = 1.5/(100·zoom) down a pixel and
 * 1.6 times that across. z is squared and c added up to 48 times while |z|² ≤ 4: a point still
 * inside is in the set and takes entry 0, one that leaves after n steps entry 1 + 253·n/48.
 * Entries 1 to 255 hold three turns of a rainbow, and entries 1 to 254 turn by one 50 times a
 * second, so the bands flow out from the set. While the orbit runs, c moves on a Lissajous path,
 * c = (-0.8 + 0.16·cos t) + (0.156 + 0.14·sin 1.3t)i with t rising 0.5 a second, and the set's
 * shape changes with it.
 *
 * After: the gallery's own, after the idea of FRACTAL3.PAS (Bas van Gaalen); not a translation.
 * The arrows pan, W and S zoom, O stops or starts the orbit, 1 to 4 stop it at four values of c,
 * and R resets.
 */
class realtime_julia final : public canvas_effect {
public:
    realtime_julia();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z_{n+1} = z_n^2 + c; z, c ∈ ℂ; |z|² ≤ 4";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a Julia set in real time, its c moving on an orbit, its palette cycling.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    euler::vec2 <float> m_center{0.0f, 0.0f}; // the point of the plane at the screen's centre
    float m_zoom = 1.0f;

    // The c of z → z² + c
    euler::complex <float> m_c{-0.7f, 0.27015f};

    bool m_animating_c = true;
    float m_orbit_time = 0.0f;
    float m_palette_timer = 0.0f;

    static constexpr int max_iterations = 48;
};

} // namespace

realtime_julia::realtime_julia() {
    reset();
}

void realtime_julia::init_palette() {
    // 0: the set itself, near black
    canvas().set_palette_color(0, neutrino::color(8, 6, 18));

    // 1..255: three turns of a rainbow, the channels' sines a third of a turn apart
    set_palette_curve(canvas(), 1, 255, sine_rainbow{3.0f, 127.5f, 127.5f});
}

void realtime_julia::reset() {
    m_center = euler::vec2 <float>{0.0f, 0.0f};
    m_zoom = 1.0f;
    m_c = euler::complex <float>{-0.7f, 0.27015f};
    m_animating_c = true;
    m_orbit_time = 0.0f;
    m_palette_timer = 0.0f;
    init_palette();
}

void realtime_julia::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // c on its orbit; the orbit's clock is read at rates 1 and 1.3, which repeat together after
    // 20π, so it wraps by that
    if (m_animating_c) {
        m_orbit_time = euler::mod(m_orbit_time + delta * 0.5f, 10.0f * euler::constants <float>::two_pi);
        constexpr orbit_params c_path{.x = {.centre = -0.8f, .amplitude = 0.16f, .shape = wave::cosine},
                                      .y = {.centre = 0.156f, .amplitude = 0.14f, .rate = 1.3f}};
        const euler::point2 <float> c = orbit(m_orbit_time, c_path);
        m_c = euler::complex <float>{c.x, c.y};
    }

    const float pan_step = (0.8f / m_zoom) * delta;
    m_center += pan_step * held_arrows(in);

    if (in.held(neutrino::key::w)) m_zoom *= (1.0f + 1.5f * delta);
    if (in.held(neutrino::key::s)) m_zoom /= (1.0f + 1.5f * delta);

    if (in.pressed(neutrino::key::o)) {
        m_animating_c = !m_animating_c;
    }

    // Four fixed values of c, each stopping the orbit
    if (in.pressed(neutrino::key::num_1)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.7f, 0.27015f};
    }
    if (in.pressed(neutrino::key::num_2)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.4f, 0.6f};
    }
    if (in.pressed(neutrino::key::num_3)) {
        m_animating_c = false;
        m_c = euler::complex <float>{-0.8f, 0.156f};
    }
    if (in.pressed(neutrino::key::num_4)) {
        m_animating_c = false;
        m_c = euler::complex <float>{0.285f, 0.01f};
    }

    // The palette turns an entry 50 times a second, whatever the tick
    m_palette_timer += delta;
    while (m_palette_timer >= 0.02f) {
        canvas().cycle_palette(1, 254, -1);
        m_palette_timer -= 0.02f;
    }
}

void realtime_julia::draw() {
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

            while (iter < max_iterations && z.norm() <= 4.0f) {
                z = z * z + m_c;
                ++iter;
            }

            if (iter >= max_iterations) {
                return 0; // in the set
            }
            return static_cast <std::uint8_t>(1 + (iter * 253 / max_iterations));
        });
    }
}

std::unique_ptr <effect_base> make_realtime_julia() {
    return std::make_unique <realtime_julia>();
}

} // namespace demoscene
