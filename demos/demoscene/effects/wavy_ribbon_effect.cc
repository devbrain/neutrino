#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Compound Sine Wave Interference & Undulating 3D Silk Ribbon.
 *
 * Origin: the gallery's own, not a port, after WAVY.PAS by Bas van Gaalen (Feb 14, 1995).
 *
 * Demonstrates:
 * - 3-frequency trigonometric Fourier synthesis: y(x) = Σ A_k · sin(ω_k x + φ_k).
 * - Multi-phase accumulator stepping (add1=+1, add2=-1, add3=-1).
 * - Multi-strand 3D silk ribbon rendering with vertical scanline gradient rasterization.
 * - Real-time Fourier harmonic decomposition (displaying individual wave components).
 * - Authentic 1995 pastel seafoam/copper palette and CRT phosphor trails.
 */
class wavy_ribbon_effect final : public canvas_effect {
public:
    wavy_ribbon_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the waves, erased where they were and drawn where they are.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_tables();
    void init_palette();

    std::array <int, 256> m_stab1{};
    std::array <int, 256> m_stab2{};
    std::array <int, 256> m_stab3{};

    std::array <std::uint8_t, 320> m_ctab{};
    std::array <std::uint8_t, 320> m_ptab{};

    int m_i1 = 0;
    int m_i2 = 25;
    int m_i3 = 100;

    int m_mode = 1;          // 0=Authentic 1995, 1=3D Silk Ribbon, 2=Phosphor Wave, 3=Fourier Spectrum
    int m_theme = 0;         // 0=Seafoam/Copper, 1=Cyberpunk Neon, 2=Aurora Borealis, 3=Golden Sunset
    float m_amplitude = 1.0f;
    float m_speed = 1.0f;
};

} // namespace

wavy_ribbon_effect::wavy_ribbon_effect() {
    init_tables();
    reset();
}

void wavy_ribbon_effect::init_tables() {
    constexpr float pi2 = euler::constants <float>::two_pi;
    for (int i = 0; i < 256; ++i) {
        const float t = static_cast <float>(i) / 255.0f;
        m_stab1[i] = static_cast <int>(euler::round(euler::sin(t * pi2) * 50.0f)) + 99;
        m_stab2[i] = static_cast <int>(euler::round(euler::cos(t * pi2 * 2.0f) * 25.0f));
        m_stab3[i] = static_cast <int>(euler::round(euler::sin(t * pi2 * 2.0f) * 25.0f));
    }
}

void wavy_ribbon_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_ctab.fill(99);
    m_ptab.fill(99);
    m_i1 = 0;
    m_i2 = 25;
    m_i3 = 100;
    m_amplitude = 1.0f;
    m_speed = 1.0f;
}

void wavy_ribbon_effect::init_palette() {
    // Themes 1 to 3 begin their ramps at entry 0, which the background then takes.
    switch (m_theme) {
    case 0: { // Authentic 1995 WAVY.PAS Seafoam / Pastel Copper
        for (int i = 1; i <= 255; ++i) {
            // port[$3C9] := i div 4; 20 + i div 5; 10 + i div 6;
            const std::uint8_t r6 = static_cast <std::uint8_t>(euler::min(63, i / 4));
            const std::uint8_t g6 = static_cast <std::uint8_t>(euler::min(63, 20 + i / 5));
            const std::uint8_t b6 = static_cast <std::uint8_t>(euler::min(63, 10 + i / 6));
            canvas().set_palette_color(static_cast <std::uint8_t>(i), neutrino::from_vga6(r6, g6, b6));
        }
        break;
    }
    case 1: // Cyberpunk Neon (Hot Pink -> Laser Violet -> Electric Turquoise)
        set_palette_gradient(canvas(), {{0, {255, 20, 120}}, {127, {195, 40, 254}}, {128, {194, 41, 255}},
                                        {255, {0, 255, 255}}});
        break;
    case 2: // Aurora Borealis (Ethereal Emerald & Indigo)
        set_palette_curve(canvas(), 0, 255, [](float t) {
            constexpr float pi = euler::constants <float>::pi;
            return neutrino::color(static_cast <std::uint8_t>(std::lround(euler::sin(t * pi) * 120.0f)),
                                   static_cast <std::uint8_t>(std::lround(40.0f + t * 215.0f)),
                                   static_cast <std::uint8_t>(std::lround(120.0f + (1.0f - t) * 135.0f)));
        });
        break;
    case 3: // Golden Sunset (Deep Crimson -> Tangerine -> Radiant Gold)
        set_palette_curve(canvas(), 0, 255, sunset_flame);
        break;
    }
    canvas().set_palette_color(0, neutrino::color(4, 6, 12)); // Midnight slate background
}

void wavy_ribbon_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, 4);
        canvas().clear(0);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_amplitude = euler::clamp(
        m_amplitude + 0.8f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 1.8f);

    m_speed = euler::clamp(
        m_speed + 1.2f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 0.2f, 3.0f);

    // Phase increment stepping (Authentic WAVY.PAS: add1=1, add2=-1, add3=-1), once a frame of
    // the 60 Hz display, as WAVY.PAS stepped once a retrace
    const int step = euler::max(1, static_cast <int>(euler::round(m_speed)));
    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        m_i1 = cycle(m_i1, 255, step);
        m_i2 = cycle(m_i2, 255, -step);
        m_i3 = cycle(m_i3, 255, -step);
        draw_frame();
    }
}

void wavy_ribbon_effect::draw_frame() {
    // Mode 0: Authentic 1995 WAVY.PAS Single Wave
    if (m_mode == 0) {
        // Save previous wave positions for clean erasure
        m_ptab = m_ctab;

        for (int x = 0; x < 320; ++x) {
            const int raw_val = m_stab1[(x + m_i1) % 255]
                              + m_stab2[(x + m_i2) % 255]
                              + m_stab3[(x + m_i3) % 255];

            // Center around 99 with amplitude scaling
            const int scaled_val = 99 + static_cast <int>(euler::round((raw_val - 99) * m_amplitude));
            const int y = euler::clamp(scaled_val, 0, 199);
            m_ctab[x] = static_cast <std::uint8_t>(y);

            // Erase previous point, plot current point
            canvas().draw_point(x, m_ptab[x], 0);
            canvas().draw_point(x, m_ctab[x], m_ctab[x]);
        }
    }
    // Mode 1: 3D Undulating Silk Ribbon with Height Spans & Shading
    else if (m_mode == 1) {
        canvas().clear(0);

        for (int x = 0; x < 320; ++x) {
            const int raw_center = m_stab1[(x + m_i1) % 255]
                                 + m_stab2[(x + m_i2) % 255]
                                 + m_stab3[(x + m_i3) % 255];
            const int y_center = 99 + static_cast <int>(euler::round((raw_center - 99) * m_amplitude));

            // Dynamic ribbon thickness simulating 3D rotation twist
            const float twist = euler::sin(static_cast <float>(x) * 0.04f + time() * 2.5f);
            const int thickness = 8 + static_cast <int>(euler::abs(twist) * 18.0f);

            const int y_top = euler::clamp(y_center - thickness, 0, 199);
            const int y_bot = euler::clamp(y_center + thickness, 0, 199);

            // Shaded vertical scanline gradient
            const int span = y_bot - y_top;
            if (span > 0) {
                for (int y = y_top; y <= y_bot; ++y) {
                    const float factor = static_cast <float>(y - y_top) / static_cast <float>(span);
                    // Specular highlight in the middle, dark edges
                    const float intensity = euler::sin(factor * euler::constants <float>::pi);
                    const int col = euler::clamp(static_cast <int>(intensity * 220.0f) + 30, 1, 255);
                    canvas().draw_point(x, y, static_cast <std::uint8_t>(col));
                }
            }

            // Crisp ribbon borders
            canvas().draw_point(x, y_top, 255);
            canvas().draw_point(x, y_bot, 220);
        }
    }
    // Mode 2: Phosphor Wave Trail / CRT Decay
    else if (m_mode == 2) {
        // Decay to ~85% each frame
        static constexpr index_table decayed = attenuate_table(218, 256);
        WITH_PIXELS(canvas(), px) {
            remap_indices(px, decayed);
        }

        for (int x = 0; x < 320; ++x) {
            const int raw_val = m_stab1[(x + m_i1) % 255]
                              + m_stab2[(x + m_i2) % 255]
                              + m_stab3[(x + m_i3) % 255];
            const int y = euler::clamp(99 + static_cast <int>(euler::round((raw_val - 99) * m_amplitude)), 1, 198);

            // Glowing anti-aliased wave head
            canvas().draw_line(x, y - 1, x, y + 1, 180);
            canvas().draw_point(x, y, 255);
        }
    }
    // Mode 3: Fourier Harmonic Decomposition
    else {
        canvas().clear(0);

        // Draw centerline
        for (int x = 0; x < 320; x += 4) {
            canvas().draw_point(x, 99, 40);
        }

        for (int x = 0; x < 320; ++x) {
            // Harmonic 1 (Fundamental Sine, ω=1)
            const int y1 = euler::clamp(m_stab1[(x + m_i1) % 255], 0, 199);
            canvas().draw_point(x, y1, 60);

            // Harmonic 2 (Cosine, ω=2)
            const int y2 = euler::clamp(99 + m_stab2[(x + m_i2) % 255], 0, 199);
            canvas().draw_point(x, y2, 100);

            // Harmonic 3 (Sine, ω=2)
            const int y3 = euler::clamp(99 + m_stab3[(x + m_i3) % 255], 0, 199);
            canvas().draw_point(x, y3, 140);

            // Compound Interference Sum
            const int raw_val = m_stab1[(x + m_i1) % 255]
                              + m_stab2[(x + m_i2) % 255]
                              + m_stab3[(x + m_i3) % 255];
            const int y_sum = euler::clamp(99 + static_cast <int>(euler::round((raw_val - 99) * m_amplitude)), 0, 199);
            canvas().draw_line(x, y_sum - 1, x, y_sum + 1, 230);
            canvas().draw_point(x, y_sum, 255);
        }
    }
}

void wavy_ribbon_effect::draw() {

}

namespace {
const registration card{{
    .number = 30,
    .name = "Compound Sine Wavy Ribbon",
    .summary = "Silk ribbons waving on summed sines",
    .original_file = "WAVY.PAS (Bas van Gaalen, 1995)",
    .author = "Bas van Gaalen",
    .math_formula = "y(x) = 50·sin(x+φ₁) + 25·cos(2x+φ₂) + 25·sin(2x+φ₃) + 99",
    .description = "Multi-harmonic sine wave interference synthesis, 3D undulating silk ribbons, and Fourier "
                   "decomposition.",
    .controls_hint = "Space: Ribbon Mode | Up/Down: Amplitude | Left/Right: Speed | C: Palette | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <wavy_ribbon_effect>();
    }}};
} // namespace

} // namespace demoscene
