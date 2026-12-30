#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Dynamic Moiré Optical Interference Patterns & Radial Harmonic Fringes.
 *
 * Origin: Classic demoscene optical effect (Pierre-Jean Turpeau / moire.c, Future Crew Panic).
 *
 * Demonstrates:
 * - Analytical dual/triple concentric ring superpositions on moving Lissajous centers.
 * - Flat XOR distance bitmask interference: ((r1 ^ r2) >> 4) & 1.
 * - Continuous wave superposition: I(x, y) = (sin(ω₁ r₁) + sin(ω₂ r₂)) / 2.
 * - Row-invariant dy² hoisting and high-performance Mode 13h inner loop evaluation.
 */
class moire_effect final : public canvas_effect {
public:
    moire_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    // The rings' centres; the arrows take the first off its path
    std::array <euler::point2 <float>, 3> m_centres{euler::point2 <float>{160.0f, 100.0f},
                                                  euler::point2 <float>{160.0f, 100.0f},
                                                  euler::point2 <float>{160.0f, 100.0f}};

    int m_mode = 0;          // 0 = Flat XOR Rings, 1 = Continuous Wave Superposition, 2 = 3-Center Sierpinski Lattice
    int m_theme = 0;         // 0 = Monochrome Opal, 1 = Electric Rainbow, 2 = Synthwave Neon, 3 = Thermal Infrared
    float m_frequency = 1.0f;
    bool m_manual_control = false;
};

} // namespace

namespace {

constexpr int k_lut_size = 1024;
constexpr int k_lut_mask = k_lut_size - 1;

const auto& get_sine_lut() {
    static const auto lut = [] {
        std::array <float, k_lut_size> table{};
        constexpr float pi2 = euler::constants <float>::two_pi;
        for (int i = 0; i < k_lut_size; ++i) {
            table[i] = euler::sin(static_cast <float>(i) / static_cast <float>(k_lut_size) * pi2);
        }
        return table;
    }();
    return lut;
}

} // namespace

moire_effect::moire_effect() {
    reset();
}

void moire_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_frequency = 1.0f;
    m_manual_control = false;
    reset_time();
}

void moire_effect::init_palette() {
    switch (m_theme) {
    case 0: // Monochrome High-Contrast Opal / Silver
        canvas().set_palette_color(0, neutrino::color(5, 8, 15));
        canvas().set_palette_color(1, neutrino::color(240, 245, 255));
        // Grey with its blue lifted by 20, at most 255
        set_palette_gradient(canvas(), {{2, {2, 2, 22}}, {235, {235, 235, 255}}, {255, {255, 255, 255}}});
        break;
    case 1: // Electric Rainbow Spectrum
        set_palette_curve(canvas(), 0, 255, hue_wheel);
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    case 2: // Synthwave Neon (Laser Violet -> Electric Magenta -> Cyan)
        set_palette_gradient(canvas(), {{0, {0, 0, 100}}, {127, {239, 20, 254}}, {128, {239, 21, 255}},
                                        {255, {0, 245, 255}}});
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    case 3: // Thermal Infrared FLIR
        // Red, then green, then blue rise in turn, each over a third of the entries
        set_palette_gradient(canvas(), {{0, {0, 0, 0}}, {85, {255, 0, 0}}, {170, {255, 255, 0}},
                                        {255, {255, 255, 255}}});
        canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));
        break;
    }
}

void moire_effect::step(float delta, const neutrino::input_snapshot& in) {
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

    m_frequency = euler::clamp(m_frequency + 0.6f * delta * held_plus_minus(in), 0.4f, 2.5f);

    // Manual control over center 1, 120 pixels a second across and 100 down
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        const euler::point2 <float> moved = m_centres[0] + euler::vec2 <float>{120.0f, 100.0f} * delta * arrows;
        m_centres[0] = euler::point2 <float>{euler::clamp(moved.x, 10.0f, 310.0f),
                                             euler::clamp(moved.y, 10.0f, 190.0f)};
        m_manual_control = true;
    }

    // Natural Lissajous wave orbit motion
    constexpr std::array <orbit_params, 3> paths{{
        {.x = {.centre = 160.0f, .amplitude = 95.0f, .rate = 1.1f},
         .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 0.7f}},
        {.x = {.centre = 160.0f, .amplitude = 95.0f, .rate = 0.9f, .shape = wave::cosine},
         .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 1.3f, .shape = wave::cosine}},
        {.x = {.centre = 160.0f, .amplitude = 75.0f, .rate = 1.5f, .phase = 1.2f},
         .y = {.centre = 100.0f, .amplitude = 45.0f, .rate = 1.7f, .phase = 0.8f, .shape = wave::cosine}},
    }};
    const float t = time();
    for (std::size_t i = m_manual_control ? 1 : 0; i < paths.size(); ++i) {
        m_centres[i] = orbit(t, paths[i]);
    }
}

void moire_effect::draw() {
    const auto& sin_lut = get_sine_lut();

    const euler::point2 <float> c1 = m_centres[0];
    const euler::point2 <float> c2 = m_centres[1];
    const euler::point2 <float> c3 = m_centres[2];
    const float freq = m_frequency;

    WITH_PIXELS(canvas(), px) {
        // Mode 0: High-Contrast Flat XOR Moiré Fringes
        if (m_mode == 0) {
            shade_pixels(px, [&](int x, int y) -> std::uint8_t {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * freq);
                const int r2 = static_cast <int>(euler::distance(c2, p) * freq);

                return checker(r1, r2, 16) ? 1 : 0;
            });
        }
        // Mode 1: Continuous Multi-Frequency Wave Interference
        else if (m_mode == 1) {
            constexpr float lut_scale = static_cast <float>(k_lut_size) / 28.0f;

            shade_pixels(px, [&](int x, int y) {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const float r1 = euler::distance(c1, p) * freq;
                const float r2 = euler::distance(c2, p) * freq;

                const int idx1 = static_cast <int>(r1 * lut_scale) & k_lut_mask;
                const int idx2 = static_cast <int>(r2 * (lut_scale * 1.33f)) & k_lut_mask;

                const float wave = (sin_lut[idx1] + sin_lut[idx2]) * 0.5f;
                const int col = static_cast <int>((wave + 1.0f) * 125.0f) + 4;
                return static_cast <std::uint8_t>(euler::clamp(col, 1, 255));
            });
        }
        // Mode 2: 3-Center Sierpinski Radial Lattice
        else {
            shade_pixels(px, [&](int x, int y) {
                const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
                const int r1 = static_cast <int>(euler::distance(c1, p) * freq);
                const int r2 = static_cast <int>(euler::distance(c2, p) * freq);
                const int r3 = static_cast <int>(euler::distance(c3, p) * freq);

                const int xor_val = ((r1 ^ r2 ^ r3) >> 3) & 0x1F;
                return static_cast <std::uint8_t>(xor_val * 8 + 4);
            });
        }
    }
}

namespace {
const registration card{{
    .number = 34,
    .name = "Moiré Optical Interference",
    .original_file = "moire.c (Pierre-Jean Turpeau, 2019)",
    .author = "Pierre-Jean Turpeau",
    .math_formula = "r_k = √((x-x_k)² + (y-y_k)²); val = (r₁ ⊕ r₂) or Σ sin(ω_k r_k)",
    .description = "Analytical concentric wave centers generating animated hyperbolic and elliptical moiré fringes.",
    .controls_hint = "Space: Interference Mode | Arrows: Move Center 1 | +/-: Density | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <moire_effect>();
    }}};
} // namespace

} // namespace demoscene
