#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/surfaces.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace demoscene {

namespace {

/**
 * @brief Image warping: each pixel of the screen shows the scene's pixel at a displaced place, the
 *        displacement a sum of moving sine waves.
 *
 * Each pixel (x, y) takes the scene's pixel at (x + dx, y + dy), truncated and kept on the screen,
 * dx and dy functions of x, y and the time, scaled by the amplitude A and, inside most of their
 * sines, by the frequency. Four fields: dx and dy each a wave along its own axis plus one along a diagonal;
 * the rows swayed sideways by a wave of y and the columns up and down by a wave of x, as a flag
 * ripples; the angle about a centre that swings round turned by 0.075·A times a sine of the
 * distance from it, a swirl; and the rows jittered by a fast wave of y, swayed sideways by an
 * amount growing with the square of the distance from row 100, and the columns rippled. The
 * scene is drawn once into a buffer of its own: a title over copper bands, a checkered floor
 * under a sky, or a grid.
 *
 * After: the gallery's own, after the idea of distort.cpp (Johan Gardhage); not a translation.
 * Space changes the field, M the scene, + and - the amplitude from 2 to 40, Up and Down the
 * frequency from 0.3 to 2.5, and R resets.
 */
class mesh_distort_effect final : public canvas_effect {
public:
    mesh_distort_effect();

    enum class DistortMode {
        LiquidRubber = 0,
        UnderwaterFlag,
        PolarVortex,
        CrtWobble,
        Count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void render_source_scene(int scene_id, std::uint8_t* dst);

    // The scene the fields sample, drawn once
    std::array <std::uint8_t, screen_pixel_count> m_source_buffer{};

    // Scene 0's title lines, the BIOS font at 3x, as pixel masks
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::bitmask m_title;
    neutrino::bitmask m_subtitle;

    DistortMode m_distort_mode = DistortMode::LiquidRubber;
    int m_scene_id = 0; // 0 = a title over copper bands, 1 = a checkered floor, 2 = a grid

    float m_amplitude = 18.0f;
    float m_frequency = 1.0f;
};

} // namespace

mesh_distort_effect::mesh_distort_effect()
    : m_title(neutrino::text_mask("NEUTRINO", m_font, {.scale = 3.0f})),
      m_subtitle(neutrino::text_mask("DEMOSCENE", m_font, {.scale = 3.0f})) {
    init_palette();
    reset();
    render_source_scene(m_scene_id, m_source_buffer.data());
}

void mesh_distort_effect::init_palette() {
    // 0..63: black to amber
    set_palette_curve(canvas(), 0, 63, power_ramp{{290.0f}, {190.0f}, {80.0f, 2.0f}});

    // 64..127: dark blue to pale cyan
    set_palette_curve(canvas(), 64, 127, power_ramp{{60.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {155.0f, 1.0f, 100.0f}});

    // 128..191: purple to magenta
    set_palette_curve(canvas(), 128, 191, power_ramp{{175.0f, 1.0f, 80.0f}, {80.0f, 2.0f}, {135.0f, 1.0f, 120.0f}});

    // 192..255: black to white
    set_palette_gradient(canvas(), {{192, {0, 0, 0}}, {255, {255, 255, 255}}});
}

void mesh_distort_effect::reset() {
    canvas().clear(0);
    m_amplitude = 18.0f;
    m_frequency = 1.0f;
    reset_time();
}

void mesh_distort_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_distort_mode = cycle(m_distort_mode, DistortMode::Count);
    }

    if (in.pressed(neutrino::key::m)) {
        m_scene_id = cycle(m_scene_id, 3);
        render_source_scene(m_scene_id, m_source_buffer.data());
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_amplitude = euler::clamp(m_amplitude + 15.0f * delta * held_plus_minus(in), 2.0f, 40.0f);

    m_frequency = euler::clamp(
        m_frequency + 0.8f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.3f, 2.5f);
}

void mesh_distort_effect::render_source_scene(int scene_id, std::uint8_t* dst) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    const pixel_rows rows(std::span <std::uint8_t>(dst, screen_pixel_count), w);

    switch (scene_id) {
    // Scene 0: the title and its shadow over copper bands
    case 0: {
        fill_rows(rows, 0, h, [](int y) {
            const float fy = static_cast <float>(y);
            const float copper = euler::sin(fy * 0.06f) * 0.5f + 0.5f;
            return static_cast <std::uint8_t>(copper * 25.0f);
        });

        // Writes the pixels of a text mask into the source buffer in one palette index.
        auto put_text = [dst](const neutrino::bitmask& text, int cx, int cy, std::uint8_t color) {
            for (int ty = 0; ty < text.height(); ++ty) {
                for (int tx = 0; tx < text.width(); ++tx) {
                    const int x = cx + tx;
                    const int y = cy + ty;
                    if (text.get(tx, ty) && x >= 0 && x < w && y >= 0 && y < h) {
                        dst[y * w + x] = color;
                    }
                }
            }
        };

        // Each line's shadow 4 pixels down and right, then the line
        put_text(m_title, (w - m_title.width()) / 2 + 4, 64 + 4, 0);
        put_text(m_title, (w - m_title.width()) / 2, 64, 55);

        put_text(m_subtitle, (w - m_subtitle.width()) / 2 + 4, 104 + 4, 0);
        put_text(m_subtitle, (w - m_subtitle.width()) / 2, 104, 115);
        break;
    }

    // Scene 1: a sky over a checkered floor in perspective
    case 1: {
        constexpr int horizon_y = 95;
        fill_rows(rows, 0, horizon_y, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(horizon_y);
            return static_cast <std::uint8_t>(64 + static_cast <int>(t * 40.0f));
        });

        const floor_params ground{.horizon = horizon_y, .centre_x = 160, .depth = 140.0f};
        shade_pixels(rows, neutrino::rect{0, horizon_y, w, h - horizon_y}, [&ground](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> uv = floor_uv(x, y, ground).uv;
            return checker(uv.x(), uv.y()) ? 175 : 135;
        });
        break;
    }

    // Scene 2: lines 20 pixels apart, with a dot where every third of them cross
    case 2:
    default: {
        shade_pixels(rows, [](int x, int y) {
            const bool grid = (x % 20 == 0 || y % 20 == 0);
            const bool node = (x % 60 == 0 && y % 60 == 0);
            std::uint8_t col = 70;
            if (grid) col = 105;
            if (node) col = 250;
            return col;
        });
        break;
    }
    }
}

void mesh_distort_effect::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    // Each pixel the scene's at (x + dx, y + dy), kept on the screen
    WITH_PIXELS(canvas(), pixels) {
        shade_pixels(pixels, [this](int x, int y) {
            const float fy = static_cast <float>(y);
            const float fx = static_cast <float>(x);
            const euler::point2 <float> p{fx, fy};
            float dx = 0.0f;
            float dy = 0.0f;

            switch (m_distort_mode) {
            case DistortMode::LiquidRubber: {
                // Each a wave along its own axis and one along a diagonal
                dx = m_amplitude * (euler::sin(fx * 0.045f * m_frequency + time() * 2.5f) +
                                    euler::cos((fx + fy) * 0.028f - time() * 1.8f));
                dy = m_amplitude * (euler::cos(fy * 0.055f * m_frequency - time() * 2.0f) +
                                    euler::sin((fy - fx) * 0.024f + time() * 1.5f));
                break;
            }

            case DistortMode::UnderwaterFlag: {
                dx = m_amplitude * euler::sin(fy * 0.075f * m_frequency + time() * 3.5f);
                dy = (m_amplitude * 0.5f) * euler::cos(fx * 0.055f * m_frequency + time() * 2.2f);
                break;
            }

            case DistortMode::PolarVortex: {
                // The vortex's centre swings on a path of its own
                constexpr orbit_params centre_path{.x = {.centre = 160.0f, .amplitude = 35.0f, .rate = 1.6f},
                                                   .y = {.centre = 100.0f, .amplitude = 25.0f, .rate = 1.9f,
                                                         .shape = wave::cosine}};
                const euler::point2 <float> c = orbit(time(), centre_path);
                const euler::vec2 <float> from_centre = p - c;
                const float r = euler::length(from_centre);
                const euler::radian <float> theta{
                    euler::atan2(from_centre.y(), from_centre.x()).value() +
                    (m_amplitude * 0.075f) * euler::sin(r * 0.045f * m_frequency - time() * 3.0f)};
                const euler::vec2 <float> shift = (c + euler::point2 <float>::polar(r, theta).vec()) - p;
                dx = shift.x();
                dy = shift.y();
                break;
            }

            case DistortMode::CrtWobble: {
                const float scanline_jitter =
                    euler::sin(fy * 0.35f * m_frequency + time() * 14.0f) * (m_amplitude * 0.3f);
                const float barrel = ((fy - 100.0f) * (fy - 100.0f)) * 0.0006f * m_amplitude;
                dx = scanline_jitter + euler::sin(time() * 4.5f) * barrel;
                dy = euler::cos(fx * 0.08f * m_frequency + time() * 3.5f) * (m_amplitude * 0.25f);
                break;
            }

            default:
                break;
            }

            const int sx = euler::clamp(static_cast <int>(fx + dx), 0, w - 1);
            const int sy = euler::clamp(static_cast <int>(fy + dy), 0, h - 1);
            return m_source_buffer[static_cast <std::size_t>(sy * w + sx)];
        });
    }
}

namespace {
const registration card{{
    .number = 46,
    .name = "2D Mesh Texture Distortion",
    .summary = "Scenes warped like liquid rubber",
    .original_file = "the gallery's own, after distort.cpp (retro-demoeffects)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "x' = x + Δx(x,y,t); y' = y + Δy(x,y,t); fb[y, x] = src[y', x']",
    .description = "Each pixel shows the scene's pixel at a place moved by sums of moving sine waves, so the "
                   "scene warps like liquid rubber, ripples, swirls or wobbles.",
    .controls_hint = "Space: Distort Engine | M: Scene Image | +/-: Amplitude | Up/Down: Frequency | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <mesh_distort_effect>();
    }}};
} // namespace

} // namespace demoscene
