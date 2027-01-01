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
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A reflection in water: the picture above the horizon copied upside down below it, row
 *        by row, each row moved by waves that grow towards the viewer.
 *
 * The picture above the horizon, 100 rows, uses palette entries 0 to 127; entries 128 to 255 are
 * the same colours darker and bluer (red / 3, green / 2 + 10, blue / 2 + 35). Water row j, from
 * the horizon down, copies picture row 99 - j moved up or down by A·sin(j/3 + φ)·j/18 rows and
 * sideways by A·cos(j/4 + ψ)·j/22 pixels, each pixel with bit 7 set, so it shows through the
 * darker half of the palette. The waves' size grows with j, so the water nearer the viewer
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
    void generate_skyline();

    static constexpr int horizon_y = 100;
    std::vector <std::uint8_t> m_skyline_buffer;

    int m_skyline_type = 0;  // 0 = a city at night, 1 = mountains under a sun, 2 = a block and a spire
    int m_theme = 0;         // 0 = blue to pink, 1 = red to gold, 2 = teal to mint
    float m_wave_amp = 1.0f;
    float m_wind_speed = 1.0f;
    float m_vertical_phase = 0.0f;   // the vertical wave's phase, the wind's 2.8 rad/s summed
    float m_horizontal_phase = 0.0f; // the horizontal ripple's, its 3.5 rad/s summed
};

} // namespace

water_reflection_effect::water_reflection_effect()
    : m_skyline_buffer(screen_width * horizon_y, 0)
{
    generate_skyline();
    reset();
}

void water_reflection_effect::generate_skyline() {
    std::fill(m_skyline_buffer.begin(), m_skyline_buffer.end(), 0);
    constexpr int w = screen_width;
    constexpr int h = horizon_y;
    const pixel_rows rows(m_skyline_buffer, w);

    if (m_skyline_type == 0) { // A city at night
        fill_rows(rows, 0, h, [](int y) {
            return static_cast <std::uint8_t>(euler::clamp((y * 25) / h + 5, 5, 30));
        });

        // A moon of four pixels, and 40 stars
        m_skyline_buffer[18 * w + 260] = 50;
        m_skyline_buffer[18 * w + 261] = 55;
        m_skyline_buffer[19 * w + 260] = 55;
        m_skyline_buffer[19 * w + 261] = 60;

        for (int i = 0; i < 40; ++i) {
            const int sx = (i * 79 + 17) % w;
            const int sy = (i * 43 + 7) % (h - 35);
            m_skyline_buffer[sy * w + sx] = 45;
        }

        // Towers
        struct building { int x, width, height; std::uint8_t col; };
        const std::array <building, 16> towers = {{
            {0, 25, 45, 35}, {20, 22, 60, 38}, {38, 28, 75, 40}, {62, 18, 50, 36},
            {76, 32, 85, 42}, {104, 24, 65, 39}, {124, 30, 92, 44}, {150, 22, 55, 37},
            {168, 35, 80, 41}, {198, 26, 68, 39}, {220, 32, 88, 43}, {248, 20, 58, 38},
            {264, 30, 72, 40}, {290, 24, 62, 38}, {308, 20, 48, 36}, {318, 15, 40, 35}
        }};

        for (const auto& b : towers) {
            const int top_y = h - b.height;
            shade_pixels(rows, neutrino::rect{b.x, top_y, b.width, h - top_y}, [&](int x, int y) -> std::uint8_t {
                std::uint8_t pixel_col = b.col;
                // Windows of 2 by 2 pixels, most of their pixels lit
                if (y > top_y + 4 && y < h - 4) {
                    if ((x % 4 == 1 || x % 4 == 2) && (y % 5 == 1 || y % 5 == 2)) {
                        if (((x * 13 + y * 7) % 5) != 0) {
                            pixel_col = 63;
                        }
                    }
                }
                return pixel_col;
            });
            // An antenna on top, its tip a beacon
            const int ant_x = b.x + b.width / 2;
            for (int y = euler::max(0, top_y - 8); y < top_y; ++y) {
                if (ant_x < w) m_skyline_buffer[y * w + ant_x] = 55;
            }
            if (top_y >= 8 && ant_x < w) m_skyline_buffer[(top_y - 8) * w + ant_x] = 62;
        }
    } else if (m_skyline_type == 1) { // Mountains under a sun
        fill_rows(rows, 0, h, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(h);
            return static_cast <std::uint8_t>(10 + t * 45.0f);
        });

        // The sun
        shade_pixels(rows, neutrino::rect{135, 35, 50, 50}, [](int x, int y) -> std::optional <std::uint8_t> {
            if (euler::length_squared(euler::vec2i{x - 160, y - 60}) < 20 * 20) {
                return std::uint8_t{63};
            }
            return std::nullopt;
        });

        // Two ranges, each two sines summed, the nearer one darker
        for (int x = 0; x < w; ++x) {
            const float fx = static_cast <float>(x);
            const int m1 = 50 + static_cast <int>(euler::sin(fx * 0.02f) * 20.0f + euler::sin(fx * 0.05f) * 12.0f);
            const int m2 =
                65 + static_cast <int>(euler::sin(fx * 0.035f + 1.2f) * 16.0f + euler::sin(fx * 0.08f) * 8.0f);

            for (int y = m1; y < h; ++y) m_skyline_buffer[y * w + x] = 32;
            for (int y = m2; y < h; ++y) m_skyline_buffer[y * w + x] = 22;
        }
    } else { // A block and a spire
        fill_rows(rows, 0, h, [](int y) {
            return static_cast <std::uint8_t>(5 + (y * 20) / h);
        });
        // The block
        shade_pixels(rows, neutrino::rect{140, 20, 40, 45}, [](int, int) -> std::uint8_t {
            return 45;
        });
        // The spire
        for (int y = 5; y < 80; ++y) {
            m_skyline_buffer[y * w + 160] = 60;
            if (y > 40) {
                m_skyline_buffer[y * w + 159] = 55;
                m_skyline_buffer[y * w + 161] = 55;
            }
        }
    }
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
    if (m_theme == 0) { // Blue to pink
        set_palette_gradient(canvas(), {{0, {0, 10, 30}}, {50, {30, 49, 119}}, {51, {31, 50, 120}},
                                        {101, {208, 109, 160}}, {102, {211, 112, 161}}, {127, {255, 245, 255}}});
    } else if (m_theme == 1) { // Red to gold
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
        m_skyline_type = cycle(m_skyline_type, 3);
        generate_skyline();
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 3);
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
            const int sample_y = euler::clamp(
                horizon_y - 1 - j + static_cast <int>(euler::sin(fj / 3.0f + vt) * (fj / 18.0f) * amp),
                0, horizon_y - 1
            );

            // The row's shift sideways
            const int offset_x = static_cast <int>(euler::cos(fj / 4.0f + ht) * (fj / 22.0f) * amp);

            const std::uint8_t* src_row = m_skyline_buffer.data() + sample_y * w;
            std::uint8_t* dst_row = px.row(horizon_y + j).data();

            for (int x = 0; x < w; ++x) {
                const int src_x = euler::clamp(x + offset_x, 0, w - 1);
                // Bit 7 set: the darker half of the palette
                dst_row[x] = static_cast <std::uint8_t>(src_row[src_x] | 0x80);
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
