#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Inverse mapping through sine waves: each pixel shows the texel at a point moved by three
 *        sines of its position and the time.
 *
 * A 160x100 texture lies in the middle of the screen. For each screen pixel (x, y), with the
 * amplitude A and the frequency f,
 *     dx = A·sin(0.045·f·y + 2.8t) + 0.35A·cos(0.040·f·x - 2.2t),
 *     dy = 0.75A·cos(0.040·f·x - 2.2t) + 0.225A·sin(0.025·f·(x + y) + 1.5t),
 * and the pixel takes the texel under (x - dx, y - dy), or the backdrop where that falls outside
 * the texture. The texture's colours sit in the middle of ramps of 32 entries, and each pixel moves
 * 12 times the cosine of its first wave's phase along its ramp, so the folds look lit. The
 * textures are red, white and blue bands, a checkerboard of 16-pixel squares, and rings 8 pixels
 * wide.
 *
 * After: the gallery's own, after the idea of SINMAP.PAS (Bas van Gaalen); not a translation. Up
 * and Down change A, Left and Right f, Space the texture, and R starts over.
 */
class sine_warp_effect final : public canvas_effect {
public:
    sine_warp_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void generate_texture_pattern();

    static constexpr int tex_w = 160;
    static constexpr int tex_h = 100;
    std::vector <std::uint8_t> m_texture;

    float m_amplitude = 18.0f;
    float m_frequency = 1.0f;
    enum class pattern { flag_bands, squares, rings, count };
    pattern m_pattern_mode = pattern::flag_bands;
};

} // namespace

sine_warp_effect::sine_warp_effect()
    : m_texture(tex_w * tex_h, 0)
{
    reset();
}

void sine_warp_effect::init_palette() {
    set_palette_gradient(canvas(), {
        // 1..32: the red band's ramp, begun at entry 0, which the backdrop takes
        {0, {100, 0, 0}}, {32, {255, 40, 40}},
        // 33..64: the white band's
        {33, {130, 130, 130}}, {64, {255, 255, 255}},
        // 65..96: the blue band's
        {65, {0, 40, 120}}, {96, {40, 140, 255}},
        // 97..128: cyan, for the squares and the rings
        {97, {40, 160, 200}}, {128, {120, 255, 255}},
        // 129..160: magenta, for the squares
        {129, {180, 20, 140}}, {160, {255, 60, 240}},
        // 161..192: gold, for the rings
        {161, {200, 140, 20}}, {192, {255, 240, 60}},
    });

    // 0: the backdrop
    canvas().set_palette_color(0, neutrino::color(10, 12, 22));
}

void sine_warp_effect::generate_texture_pattern() {
    const pixel_rows rows(m_texture, tex_w);

    switch (m_pattern_mode) {
    case pattern::flag_bands:
        // Red, white and blue bands, the Dutch flag's
        fill_rows(rows, 0, tex_h / 3, 16);
        fill_rows(rows, tex_h / 3, (2 * tex_h) / 3, 48);
        fill_rows(rows, (2 * tex_h) / 3, tex_h, 80);
        break;
    case pattern::squares:
        // Cyan and magenta squares
        shade_pixels(rows, [](int x, int y) -> std::uint8_t {
            return checker(x, y, 16) ? 112 : 144;
        });
        break;
    case pattern::rings:
        // Gold and cyan rings round the middle
        shade_pixels(rows, [](int x, int y) -> std::uint8_t {
            const float r = euler::length(
                euler::vec2 <float>{static_cast <float>(x - tex_w / 2), static_cast <float>(y - tex_h / 2)});
            const bool ring = (static_cast <int>(r / 8.0f) & 1) != 0;
            return ring ? 176 : 112;
        });
        break;
    default:
        break;
    }
}

void sine_warp_effect::reset() {
    m_amplitude = 18.0f;
    m_frequency = 1.0f;
    m_pattern_mode = pattern::flag_bands;
    reset_time();
    init_palette();
    generate_texture_pattern();
}

void sine_warp_effect::step(float delta, const neutrino::input_snapshot& in) {
    m_amplitude = euler::clamp(
        m_amplitude + 15.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 2.0f, 40.0f);

    m_frequency = euler::clamp(m_frequency + 0.6f * delta * held_axis(in, neutrino::key::left, neutrino::key::right),
                               0.4f, 2.5f);

    if (in.pressed(neutrino::key::space)) {
        m_pattern_mode = cycle(m_pattern_mode, pattern::count);
        generate_texture_pattern();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void sine_warp_effect::draw() {
    constexpr int screen_center_x = screen_width / 2;
    constexpr int screen_center_y = screen_height / 2;

    const int offset_x = screen_center_x - tex_w / 2;
    const int offset_y = screen_center_y - tex_h / 2;

    // Inverse mapping: each screen pixel works out its waves' offset and reads the texture there;
    // the backdrop's entry 0 where that falls outside the texture
    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [&](int sx, int sy) -> std::uint8_t {
            const float fsy = static_cast <float>(sy);
            const float fsx = static_cast <float>(sx);

            // Three waves move the point; the first one's slope shades it
            const auto [wave1, slope] = euler::sincos(fsy * 0.045f * m_frequency + time() * 2.8f);
            const float wave2 = euler::cos(fsx * 0.040f * m_frequency - time() * 2.2f);
            const float wave3 = euler::sin((fsx + fsy) * 0.025f * m_frequency + time() * 1.5f);

            const float dx = m_amplitude * wave1 + (m_amplitude * 0.35f) * wave2;
            // y's amplitude three quarters of x's
            const float amplitude_y = 0.75f * m_amplitude;
            const float dy = amplitude_y * wave2 + (amplitude_y * 0.30f) * wave3;

            // The screen's point back in the texture's coordinates (u, v)
            const int u = static_cast <int>(euler::floor(fsx - static_cast <float>(offset_x) - dx));
            const int v = static_cast <int>(euler::floor(fsy - static_cast <float>(offset_y) - dy));

            if (u >= 0 && u < tex_w && v >= 0 && v < tex_h) {
                const std::uint8_t base_color = m_texture[static_cast <std::size_t>(v * tex_w + u)];

                // The first wave's slope moves the colour along its ramp, so the folds look lit
                const int shade_offset = static_cast <int>(slope * 12.0f);

                return static_cast <std::uint8_t>(euler::clamp(static_cast <int>(base_color) + shade_offset, 1, 255));
            }
            return 0;
        });
    }
}

namespace {
const registration card{{
    .number = 12,
    .name = "Sine Warp",
    .summary = "A texture rippled by sine waves",
    .original_file = "the gallery's own, after SINMAP.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "(u, v) = (x, y) - (A·sin(0.045·f·y + 2.8t) + 0.35A·cos(0.04·f·x - 2.2t), "
                    "0.75A·cos(0.04·f·x - 2.2t) + 0.225A·sin(0.025·f·(x + y) + 1.5t))",
    .description = "A texture warped by sines: each pixel shows the texture at a point moved by them.",
    .controls_hint = "Up/Down: Amplitude | Left/Right: Frequency | Space: Pattern | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <sine_warp_effect>();
    }}};
} // namespace

} // namespace demoscene
