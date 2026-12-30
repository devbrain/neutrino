#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <cmath>
#include <numbers>
#include <memory>
#include <euler/math/basic.hh>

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
    float m_pan_x = 0.0f;
    float m_pan_y = 0.0f;
};

} // namespace

xor_patterns_effect::xor_patterns_effect() {
    reset();
}

void xor_patterns_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_scale = 1.0f;
    m_pan_x = 0.0f;
    m_pan_y = 0.0f;
    reset_time();
}

void xor_patterns_effect::init_palette() {
    switch (m_theme) {
    case 0: // Neon Amethyst / Violet Pink (Authentic xorcircles style)
        set_palette_curve(canvas(), 0, 255, [](float t) {
            constexpr float pi = std::numbers::pi_v<float>;
            return neutrino::color(static_cast<uint8_t>(std::lround(140.0f + std::sin(t * 2.0f * pi) * 110.0f)),
                                   static_cast<uint8_t>(std::lround(30.0f + std::cos(t * pi) * 30.0f)),
                                   static_cast<uint8_t>(std::lround(180.0f + std::cos(t * 2.0f * pi) * 75.0f)));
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

    m_pan_x += 120.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right);
    m_pan_y += 100.0f * delta * held_axis(in, neutrino::key::up, neutrino::key::down);
}

void xor_patterns_effect::draw() {
    WITH_PIXELS(canvas(), px) {
        // Mode 0: Concentric Orbital XOR Circles (Authentic xorcircles.cpp)
        if (m_mode == 0) {
            const float frame = time() * 1.5f;
            const float cx1 = 160.0f + 85.0f * std::cos(frame);
            const float cy1 = 100.0f + 50.0f * std::sin(frame * 3.3f);
            const float cx2 = 160.0f + 85.0f * std::cos(frame + 1.66f);
            const float cy2 = 100.0f + 50.0f * std::sin((frame + 1.66f) * 3.3f);

            for (int y = 0; y < screen_height; ++y) {
                const float dy1 = static_cast<float>(y) - cy1;
                const float dy2 = static_cast<float>(y) - cy2;
                const float dy1_sq = dy1 * dy1;
                const float dy2_sq = dy2 * dy2;
                uint8_t* row = px.row(y).data();

                for (int x = 0; x < screen_width; ++x) {
                    const float dx1 = static_cast<float>(x) - cx1;
                    const float dx2 = static_cast<float>(x) - cx2;

                    const int r1 = static_cast<int>(std::sqrt(dx1 * dx1 + dy1_sq) * (1.6f * m_scale));
                    const int r2 = static_cast<int>(std::sqrt(dx2 * dx2 + dy2_sq) * (1.6f * m_scale));

                    row[x] = static_cast<uint8_t>((r1 ^ r2) & 0xFF);
                }
            }
        }
        // Mode 1: Classic Sierpinski Fractal Carpet (x ⊕ y)
        else if (m_mode == 1) {
            const float t_shift = time() * 30.0f;
            const float scale = m_scale;
            const float ox = m_pan_x + t_shift;
            const float oy = m_pan_y + t_shift * 0.5f;

            for (int y = 0; y < screen_height; ++y) {
                const int iy = static_cast<int>((static_cast<float>(y) + oy) * scale);
                uint8_t* row = px.row(y).data();

                for (int x = 0; x < screen_width; ++x) {
                    const int ix = static_cast<int>((static_cast<float>(x) + ox) * scale);
                    row[x] = static_cast<uint8_t>((ix ^ iy) & 0xFF);
                }
            }
        }
        // Mode 2: Multi-Layer Bitwise Automata Mandala
        else {
            const int shift_t = static_cast<int>(time() * 45.0f);
            const float scale = m_scale;
            const float ox = m_pan_x;
            const float oy = m_pan_y;

            for (int y = 0; y < screen_height; ++y) {
                const int iy = static_cast<int>((static_cast<float>(y) + oy) * scale);
                uint8_t* row = px.row(y).data();

                for (int x = 0; x < screen_width; ++x) {
                    const int ix = static_cast<int>((static_cast<float>(x) + ox) * scale);

                    const int p1 = (ix + shift_t) ^ iy;
                    const int p2 = ix ^ (iy + shift_t);
                    const int prod = (ix * iy) >> 7;

                    const int result = (p1 ^ p2 ^ prod) & 0xFF;
                    row[x] = static_cast<uint8_t>(result);
                }
            }
        }
    }
}

namespace {
const registration card{{
    .number = 36,
    .name = "XOR Fractals & Circles",
    .original_file = "xorcircles.cpp (Johan Gardhage, 1990s Demoresearch)",
    .author = "Johan Gardhage & Sean Palmer",
    .math_formula = "C(x, y) = r₁(x, y) ⊕ r₂(x, y); Sierpinski: (x ⊕ y) mod 256",
    .description = "Bitwise coordinate superposition and orbital concentric circle XOR generating infinite Sierpinski "
                   "fractals.",
    .controls_hint = "Space: Pattern Mode | +/-: Scale / Zoom | Arrows: Pan (Carpet, Mandala) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<xor_patterns_effect>();
    }}};
} // namespace

} // namespace demoscene
