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
 * @brief A wave made of three sine tables summed, each read at its own moving phase.
 *
 * The tables hold 256 entries: 50·sin of one turn plus 99, 25·cos of two turns and 25·sin of two
 * turns. Column x's row is the sum of the three read at x plus their phases, all modulo 255;
 * 60 times a second the first phase steps on and the other two step back, so the parts slide
 * against each other and the wave changes shape as it moves. The amplitude scales the sum about
 * row 99. Space shows it four ways: a dot a column, in the colour of its row, the last frame's dot
 * erased (WAVY.PAS's way); a ribbon, each column a span about the wave shaded bright in the middle
 * and dark at the edges, its half-thickness 8 to 26 rows on a travelling sine; a wave whose old
 * frames fade, every pixel's index times 218/256 each frame; and the three sines apart about a
 * dotted middle line, beside their sum.
 *
 * After: the gallery's own, after the idea of WAVY.PAS (Bas van Gaalen); not a translation. C
 * changes the colours (WAVY.PAS's sea green, pink to cyan, blue to green, red to gold), Up and
 * Down the amplitude, Left and Right the speed; R clears the screen and sets the first phase back
 * to 0.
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

    std::array <int, 256> m_wave_1{};
    std::array <int, 256> m_wave_2{};
    std::array <int, 256> m_wave_3{};

    std::array <std::uint8_t, 320> m_rows{};
    std::array <std::uint8_t, 320> m_last_rows{};

    int m_phase_1 = 0;
    int m_phase_2 = 25;
    int m_phase_3 = 100;

    int m_mode = 1;          // 0 = WAVY.PAS's dots, 1 = a shaded ribbon, 2 = a fading wave, 3 = the three sines
    int m_theme = 0;         // 0 = WAVY.PAS's sea green, 1 = pink to cyan, 2 = blue to green, 3 = red to gold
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
        m_wave_1[i] = static_cast <int>(euler::round(euler::sin(t * pi2) * 50.0f)) + 99;
        m_wave_2[i] = static_cast <int>(euler::round(euler::cos(t * pi2 * 2.0f) * 25.0f));
        m_wave_3[i] = static_cast <int>(euler::round(euler::sin(t * pi2 * 2.0f) * 25.0f));
    }
}

void wavy_ribbon_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_rows.fill(99);
    m_last_rows.fill(99);
    m_phase_1 = 0;
    m_phase_2 = 25;
    m_phase_3 = 100;
    m_amplitude = 1.0f;
    m_speed = 1.0f;
}

void wavy_ribbon_effect::init_palette() {
    // Themes 1 to 3 begin their ramps at entry 0, which the background then takes.
    switch (m_theme) {
    case 0: { // WAVY.PAS's sea green
        for (int i = 1; i <= 255; ++i) {
            // port[$3C9] := i div 4; 20 + i div 5; 10 + i div 6;
            const std::uint8_t r6 = static_cast <std::uint8_t>(euler::min(63, i / 4));
            const std::uint8_t g6 = static_cast <std::uint8_t>(euler::min(63, 20 + i / 5));
            const std::uint8_t b6 = static_cast <std::uint8_t>(euler::min(63, 10 + i / 6));
            canvas().set_palette_color(static_cast <std::uint8_t>(i), neutrino::from_vga6(r6, g6, b6));
        }
        break;
    }
    case 1: // Pink to violet to cyan
        set_palette_gradient(canvas(), {{0, {255, 20, 120}}, {127, {195, 40, 254}}, {128, {194, 41, 255}},
                                        {255, {0, 255, 255}}});
        break;
    case 2: // Blue to green
        set_palette_curve(canvas(), 0, 255, [](float t) {
            constexpr float pi = euler::constants <float>::pi;
            return neutrino::color(static_cast <std::uint8_t>(std::lround(euler::sin(t * pi) * 120.0f)),
                                   static_cast <std::uint8_t>(std::lround(40.0f + t * 215.0f)),
                                   static_cast <std::uint8_t>(std::lround(120.0f + (1.0f - t) * 135.0f)));
        });
        break;
    case 3: // Red to gold
        set_palette_curve(canvas(), 0, 255, red_gold_ramp);
        break;
    }
    canvas().set_palette_color(0, neutrino::color(4, 6, 12)); // the background, near black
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

    // The phases step once a frame of a 60 Hz display, the first on and the others back, as
    // WAVY.PAS stepped them once a retrace
    const int step = euler::max(1, static_cast <int>(euler::round(m_speed)));
    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        m_phase_1 = cycle(m_phase_1, 255, step);
        m_phase_2 = cycle(m_phase_2, 255, -step);
        m_phase_3 = cycle(m_phase_3, 255, -step);
        draw_frame();
    }
}

void wavy_ribbon_effect::draw_frame() {
    // WAVY.PAS's dots
    if (m_mode == 0) {
        // Where the dots were, to erase them
        m_last_rows = m_rows;

        for (int x = 0; x < 320; ++x) {
            const int raw_val = m_wave_1[(x + m_phase_1) % 255]
                              + m_wave_2[(x + m_phase_2) % 255]
                              + m_wave_3[(x + m_phase_3) % 255];

            // Scaled about row 99
            const int scaled_val = 99 + static_cast <int>(euler::round((raw_val - 99) * m_amplitude));
            const int y = euler::clamp(scaled_val, 0, 199);
            m_rows[x] = static_cast <std::uint8_t>(y);

            canvas().draw_point(x, m_last_rows[x], 0);
            canvas().draw_point(x, m_rows[x], m_rows[x]);
        }
    }
    // A shaded ribbon, a gradient column at each x
    else if (m_mode == 1) {
        canvas().clear(0);

        for (int x = 0; x < 320; ++x) {
            const int raw_center = m_wave_1[(x + m_phase_1) % 255]
                                 + m_wave_2[(x + m_phase_2) % 255]
                                 + m_wave_3[(x + m_phase_3) % 255];
            const int y_center = 99 + static_cast <int>(euler::round((raw_center - 99) * m_amplitude));

            // Its half-thickness, 8 to 26 rows, on a sine moving along it, as if it twisted
            const float twist = euler::sin(static_cast <float>(x) * 0.04f + time() * 2.5f);
            const int thickness = 8 + static_cast <int>(euler::abs(twist) * 18.0f);

            const int y_top = euler::clamp(y_center - thickness, 0, 199);
            const int y_bot = euler::clamp(y_center + thickness, 0, 199);

            const int span = y_bot - y_top;
            if (span > 0) {
                for (int y = y_top; y <= y_bot; ++y) {
                    const float factor = static_cast <float>(y - y_top) / static_cast <float>(span);
                    // Bright in the middle, dark at the edges
                    const float intensity = euler::sin(factor * euler::constants <float>::pi);
                    const int col = euler::clamp(static_cast <int>(intensity * 220.0f) + 30, 1, 255);
                    canvas().draw_point(x, y, static_cast <std::uint8_t>(col));
                }
            }

            // Its edges
            canvas().draw_point(x, y_top, 255);
            canvas().draw_point(x, y_bot, 220);
        }
    }
    // A wave whose old frames fade
    else if (m_mode == 2) {
        // Every index times 218/256, about 85%, each frame
        static constexpr index_table decayed = attenuate_table(218, 256);
        WITH_PIXELS(canvas(), px) {
            remap_indices(px, decayed);
        }

        for (int x = 0; x < 320; ++x) {
            const int raw_val = m_wave_1[(x + m_phase_1) % 255]
                              + m_wave_2[(x + m_phase_2) % 255]
                              + m_wave_3[(x + m_phase_3) % 255];
            const int y = euler::clamp(99 + static_cast <int>(euler::round((raw_val - 99) * m_amplitude)), 1, 198);

            // Three pixels, the middle one brightest
            canvas().draw_line(x, y - 1, x, y + 1, 180);
            canvas().draw_point(x, y, 255);
        }
    }
    // The three sines drawn apart
    else {
        canvas().clear(0);

        // A dotted middle line
        for (int x = 0; x < 320; x += 4) {
            canvas().draw_point(x, 99, 40);
        }

        for (int x = 0; x < 320; ++x) {
            // The sine of one turn
            const int y1 = euler::clamp(m_wave_1[(x + m_phase_1) % 255], 0, 199);
            canvas().draw_point(x, y1, 60);

            // The cosine of two turns
            const int y2 = euler::clamp(99 + m_wave_2[(x + m_phase_2) % 255], 0, 199);
            canvas().draw_point(x, y2, 100);

            // The sine of two turns
            const int y3 = euler::clamp(99 + m_wave_3[(x + m_phase_3) % 255], 0, 199);
            canvas().draw_point(x, y3, 140);

            // Their sum
            const int raw_val = m_wave_1[(x + m_phase_1) % 255]
                              + m_wave_2[(x + m_phase_2) % 255]
                              + m_wave_3[(x + m_phase_3) % 255];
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
    .original_file = "the gallery's own, after WAVY.PAS (1995)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "y(x) = 50·sin(x+φ₁) + 25·cos(2x+φ₂) + 25·sin(2x+φ₃) + 99",
    .description = "A sum of three sines drawn as a wave and as a shaded ribbon, and the three sines apart.",
    .controls_hint = "Space: Ribbon Mode | Up/Down: Amplitude | Left/Right: Speed | C: Palette | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <wavy_ribbon_effect>();
    }}};
} // namespace

} // namespace demoscene
