#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <cmath>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Bitwise XOR Fractal Automata, Concentric Circles & Sierpinski Carpets.
 *
 * Origin: Classic 1980s-1990s demoscene staple (Johan Gardhage / xorcircles.cpp, Sean Palmer).
 *
 * Demonstrates:
 * - Bitwise coordinate superposition generating infinite self-similar Sierpinski fractal lattices:
 *   C(x, y) = (x ⊕ y) mod 256.
 * - Dynamic moving multi-center circular distance XOR: C(x, y) = r₁(x, y) ⊕ r₂(x, y).
 * - Animated 8-bit modular XOR automata mandala.
 * - Moving centers and time-shifted coordinates producing continuous hypnotic motion.
 */
class xor_patterns_effect final : public canvas_effect {
public:
    xor_patterns_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    int m_mode = 0;          // 0 = Orbital XOR Circles, 1 = Sierpinski Fractal Carpet, 2 = Bitwise Automata Mandala
    int m_theme = 0;         // 0 = Neon Amethyst, 1 = Amber Flame, 2 = Laser Cyan, 3 = Phosphor Green
    float m_scale = 1.0f;
    euler::vec2 <float> m_pan{0.0f, 0.0f};
};

} // namespace

xor_patterns_effect::xor_patterns_effect() {
    reset();
}

void xor_patterns_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_scale = 1.0f;
    m_pan = euler::vec2 <float>{0.0f, 0.0f};
    reset_time();
}

void xor_patterns_effect::init_palette() {
    switch (m_theme) {
    case 0: // Neon Amethyst / Violet Pink (Authentic xorcircles style)
        set_palette_curve(canvas(), 0, 255, [](float t) {
            constexpr float pi = euler::constants <float>::pi;
            constexpr float two_pi = euler::constants <float>::two_pi;
            return neutrino::color(static_cast <std::uint8_t>(std::lround(140.0f + euler::sin(t * two_pi) * 110.0f)),
                                   static_cast <std::uint8_t>(std::lround(30.0f + euler::cos(t * pi) * 30.0f)),
                                   static_cast <std::uint8_t>(std::lround(180.0f + euler::cos(t * two_pi) * 75.0f)));
        });
        break;
    case 1: // Amber Cyberpunk Flame
        set_palette_curve(canvas(), 0, 255, sunset_flame);
        break;
    case 2: // Laser Cyan Matrix
        set_palette_curve(canvas(), 0, 255, power_ramp{{60.0f, 2.0f}, {205.0f, 1.0f, 50.0f}, {135.0f, 1.0f, 120.0f}});
        break;
    case 3: // Monochromatic Phosphor Green
        set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {255, {40, 255, 40}}});
        break;
    }
}

void xor_patterns_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, 3);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_scale = euler::clamp(m_scale + 1.2f * delta * held_plus_minus(in), 0.25f, 4.0f);

    // 120 pixels a second across, 100 down
    m_pan += euler::vec2 <float>{120.0f, 100.0f} * delta * held_arrows(in);
}

void xor_patterns_effect::draw() {
    WITH_PIXELS(canvas(), px) {
        // Mode 0: Concentric Orbital XOR Circles (Authentic xorcircles.cpp)
        if (m_mode == 0) {
            // Two centres on one path, the second 1.66 behind along it
            constexpr orbit_params path{.x = {.centre = 160.0f, .amplitude = 85.0f, .shape = wave::cosine},
                                        .y = {.centre = 100.0f, .amplitude = 50.0f, .rate = 3.3f}};
            const float frame = time() * 1.5f;
            const euler::point2 <float> c1 = orbit(frame, path);
            const euler::point2 <float> c2 = orbit(frame + 1.66f, path);

            shade_pixels(px, [&](int x, int y) -> std::uint8_t {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * (1.6f * m_scale));
                const int r2 = static_cast <int>(euler::distance(c2, p) * (1.6f * m_scale));

                return static_cast <std::uint8_t>((r1 ^ r2) & 0xFF);
            });
        }
        // Mode 1: Classic Sierpinski Fractal Carpet (x ⊕ y)
        else if (m_mode == 1) {
            // The carpet drifts 30 pixels a second across and 15 down
            const float t_shift = time() * 30.0f;
            const float scale = m_scale;
            const euler::vec2 <float> offset = m_pan + euler::vec2 <float>{1.0f, 0.5f} * t_shift;

            shade_pixels(px, [scale, offset](int x, int y) -> std::uint8_t {
                const int iy = static_cast <int>(euler::floor((static_cast <float>(y) + offset.y()) * scale));
                const int ix = static_cast <int>(euler::floor((static_cast <float>(x) + offset.x()) * scale));
                return static_cast <std::uint8_t>((ix ^ iy) & 0xFF);
            });
        }
        // Mode 2: Multi-Layer Bitwise Automata Mandala
        else {
            const int shift_t = static_cast <int>(time() * 45.0f);
            const float scale = m_scale;
            const float ox = m_pan.x();
            const float oy = m_pan.y();

            shade_pixels(px, [shift_t, scale, ox, oy](int x, int y) -> std::uint8_t {
                const int iy = static_cast <int>(euler::floor((static_cast <float>(y) + oy) * scale));
                const int ix = static_cast <int>(euler::floor((static_cast <float>(x) + ox) * scale));

                const int p1 = (ix + shift_t) ^ iy;
                const int p2 = ix ^ (iy + shift_t);
                // Bits 7..14 of ix·iy are read, which depend on ix and iy only modulo 2^15: so
                // they are reduced first, and the product never overflows an int
                const int prod = ((ix & 0x7fff) * (iy & 0x7fff)) >> 7;

                const int result = (p1 ^ p2 ^ prod) & 0xFF;
                return static_cast <std::uint8_t>(result);
            });
        }
    }
}

namespace {
const registration card{{
    .number = 36,
    .name = "XOR Fractals & Circles",
    .summary = "Sierpinski patterns and circles by XOR",
    .original_file = "xorcircles.cpp (Johan Gardhage, 1990s Demoresearch)",
    .author = "Johan Gardhage & Sean Palmer",
    .math_formula = "C(x, y) = r₁(x, y) ⊕ r₂(x, y); Sierpinski: (x ⊕ y) mod 256",
    .description = "Bitwise coordinate superposition and orbital concentric circle XOR generating infinite Sierpinski "
                   "fractals.",
    .controls_hint = "Space: Pattern Mode | +/-: Scale / Zoom | Arrows: Pan (Carpet, Mandala) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <xor_patterns_effect>();
    }}};
} // namespace

} // namespace demoscene
