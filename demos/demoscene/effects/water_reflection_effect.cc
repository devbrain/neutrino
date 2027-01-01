#include "../gallery/backdrops/skylines.hh"
#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A reflection in water: the picture above the horizon copied upside down below it, row
 *        by row, each row moved by waves that grow towards the viewer.
 *
 * The picture above the horizon, a skyline 100 rows tall, is in palette entries 0 to 127; entries
 * 128 to 255 are the same colours darker and bluer (red / 3, green / 2 + 10, blue / 2 + 35). Water
 * row j, from the horizon down, copies picture row 99 - j moved up or down by A·sin(j/3 + φ)·j/18
 * rows and sideways by A·cos(j/4 + ψ)·j/22 pixels, each pixel with bit 7 set, so it shows through
 * the darker half of the palette. The waves' size grows with j, so the water nearer the viewer
 * ripples more; φ and ψ turn at 2.8 and 3.5 radians a second times the wind. The horizon's row is
 * then drawn over with entry 220.
 *
 * After: the gallery's own, after the idea of reflet.c (Pierre-Jean Turpeau); not a translation.
 * Space changes the picture (a city at night, mountains under a sun, a block and a spire), C the
 * colours (blue to pink, red to gold, teal to mint), Up and Down the waves' size, Left and Right
 * the wind, and R puts the waves and the wind back.
 */
class water_reflection_effect final : public canvas_effect {
public:
    water_reflection_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();

    static constexpr int horizon_y = skyline_height;
    std::vector <std::uint8_t> m_skyline_buffer;
    skyline m_skyline = skyline::city_at_night;
    enum class theme { blue_to_pink, red_to_gold, teal_to_mint, count };
    theme m_theme = theme::blue_to_pink;
    float m_wave_amp = 1.0f;
    float m_wind_speed = 1.0f;
    float m_vertical_phase = 0.0f;   // the vertical wave's phase, the wind's 2.8 rad/s summed
    float m_horizontal_phase = 0.0f; // the horizontal ripple's, its 3.5 rad/s summed
};

} // namespace

water_reflection_effect::water_reflection_effect()
    : m_skyline_buffer(screen_width * horizon_y, 0)
{
    draw_skyline(m_skyline, m_skyline_buffer);
    reset();
}

void water_reflection_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_wave_amp = 1.0f;
    m_wind_speed = 1.0f;
    m_vertical_phase = 0.0f;
    m_horizontal_phase = 0.0f;
}

void water_reflection_effect::init_palette() {
    // 0 to 127: the picture's colours, each theme begun at entry 0, which black then takes
    if (m_theme == theme::blue_to_pink) {
        set_palette_gradient(canvas(), {{0, {0, 10, 30}}, {50, {30, 49, 119}}, {51, {31, 50, 120}},
                                        {101, {208, 109, 160}}, {102, {211, 112, 161}}, {127, {255, 245, 255}}});
    } else if (m_theme == theme::red_to_gold) {
        set_palette_curve(canvas(), 0, 127, power_ramp{{290.0f}, {210.0f, 2.0f}, {70.0f, 3.0f}});
    } else { // Teal to mint
        set_palette_curve(canvas(), 0, 127, power_ramp{{60.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {140.0f, 1.0f, 60.0f}});
    }
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));

    // 128 to 255: the same colours as the water shows them, darker and bluer
    for (int k = 0; k < 128; ++k) {
        const neutrino::color col = canvas().get_palette_color(k);
        const std::uint8_t wr = col.r / 3;
        const std::uint8_t wg = col.g / 2 + 10;
        const std::uint8_t wb = col.b / 2 + 35;
        canvas().set_palette_color(static_cast <std::uint8_t>(k + 128), neutrino::color(wr, wg, wb));
    }
}

void water_reflection_effect::step(float delta, const neutrino::input_snapshot& in) {
    // The wind sets the waves' rates, so a change of wind changes how fast they move, not where
    // they are; each phase within one turn
    constexpr float two_pi = euler::constants <float>::two_pi;
    m_vertical_phase = euler::mod(m_vertical_phase + 2.8f * m_wind_speed * delta, two_pi);
    m_horizontal_phase = euler::mod(m_horizontal_phase + 3.5f * m_wind_speed * delta, two_pi);

    if (in.pressed(neutrino::key::space)) {
        m_skyline = cycle(m_skyline, skyline::count);
        draw_skyline(m_skyline, m_skyline_buffer);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, theme::count);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_wave_amp = euler::clamp(
        m_wave_amp + 1.2f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.1f, 2.5f);

    m_wind_speed = euler::clamp(
        m_wind_speed + 1.2f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 0.2f, 3.0f);
}

void water_reflection_effect::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    constexpr int water_h = h - horizon_y;

    WITH_PIXELS(canvas(), px) {
        // The picture above the horizon
        copy_rows(px, m_skyline_buffer);

        // The water: the picture's rows upside down, each moved by the waves
        const float vt = m_vertical_phase;
        const float ht = m_horizontal_phase;
        const float amp = m_wave_amp;

        for (int j = 0; j < water_h; ++j) {
            const float fj = static_cast <float>(j);

            // The row read: the mirrored one moved up or down, the more the nearer the viewer
            const int sample_y = horizon_y - 1 - j + static_cast <int>(euler::sin(fj / 3.0f + vt) * (fj / 18.0f) * amp);

            // The row's shift sideways
            const int offset_x = static_cast <int>(euler::cos(fj / 4.0f + ht) * (fj / 22.0f) * amp);

            std::uint8_t* dst_row = px.row(horizon_y + j).data();

            for (int x = 0; x < w; ++x) {
                // Bit 7 set: the darker half of the palette
                dst_row[x] = static_cast <std::uint8_t>(
                    sample_clamped(m_skyline_buffer, {w, horizon_y}, x + offset_x, sample_y) | 0x80);
            }
        }

        // The horizon's row
        fill_rows(px, horizon_y, horizon_y + 1, 220);
    }
}

namespace {
const registration card{{
    .number = 37,
    .name = "Water Surface Reflection",
    .summary = "A skyline reflected in rippling water",
    .original_file = "the gallery's own, after reflet.c (2020)",
    .author = "the gallery, after Pierre-Jean Turpeau",
    .math_formula = "y' = H_sky - j + A·sin(j/3 + ω t)·j/18; x' = A·cos(j/4 + ω t)·j/22",
    .description = "A skyline reflected upside down in water, each row of the reflection moved by waves that grow "
                   "towards the viewer.",
    .controls_hint = "Space: Skyline Theme | Up/Down: Wave Amplitude | Left/Right: Wind Speed | C: Palette | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <water_reflection_effect>();
    }}};
} // namespace

} // namespace demoscene
