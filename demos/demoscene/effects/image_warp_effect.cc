#include "../gallery/backdrops/warp_pictures.hh"
#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Image warping: each pixel of the screen shows the scene's pixel at a displaced place, the
 *        displacement a sum of moving sine waves.
 *
 * Each pixel (x, y) takes the scene's pixel at (x + dx, y + dy), truncated and kept on the screen,
 * dx and dy functions of x, y and the time, scaled by the amplitude A and, inside most of their
 * sines, by the frequency. Four fields: dx and dy each a wave along its own axis plus one along a
 * diagonal; the rows swayed sideways by a wave of y and the columns up and down by a wave of x, as
 * a flag ripples; the angle about a centre that swings round turned by 0.075·A times a sine of the
 * distance from it, a swirl; and the rows jittered by a fast wave of y, swayed sideways by an
 * amount growing with the square of the distance from row 100, and the columns rippled. The scene
 * is drawn once into a buffer of its own: a title over copper bands, a checkered floor under a
 * sky, or a grid.
 *
 * After: the gallery's own, after the idea of distort.cpp (Johan Gardhage); not a translation.
 * Space changes the field, M the scene, + and - the amplitude from 2 to 40, Up and Down the
 * frequency from 0.3 to 2.5, and R resets.
 */
class image_warp_effect final : public canvas_effect {
public:
    image_warp_effect();

    enum class warp {
        rubber = 0,
        ripples,
        swirl,
        wobble,
        count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    warp_pictures m_pictures;
    // The scene the fields sample, drawn once
    std::array <std::uint8_t, screen_pixel_count> m_source_buffer{};

    warp m_warp = warp::rubber;
    warp_picture m_picture = warp_picture::copper_title;

    float m_amplitude = 18.0f;
    float m_frequency = 1.0f;
};

} // namespace

image_warp_effect::image_warp_effect() {
    set_warp_palette(canvas());
    reset();
    m_pictures.draw(m_picture, m_source_buffer);
}

void image_warp_effect::reset() {
    canvas().clear(0);
    m_amplitude = 18.0f;
    m_frequency = 1.0f;
    reset_time();
}

void image_warp_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_warp = cycle(m_warp, warp::count);
    }

    if (in.pressed(neutrino::key::m)) {
        m_picture = cycle(m_picture, warp_picture::count);
        m_pictures.draw(m_picture, m_source_buffer);
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_amplitude = euler::clamp(m_amplitude + 15.0f * delta * held_plus_minus(in), 2.0f, 40.0f);

    m_frequency = euler::clamp(
        m_frequency + 0.8f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.3f, 2.5f);
}

void image_warp_effect::draw() {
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

            switch (m_warp) {
            case warp::rubber: {
                // Each a wave along its own axis and one along a diagonal
                dx = m_amplitude * (euler::sin(fx * 0.045f * m_frequency + time() * 2.5f) +
                                    euler::cos((fx + fy) * 0.028f - time() * 1.8f));
                dy = m_amplitude * (euler::cos(fy * 0.055f * m_frequency - time() * 2.0f) +
                                    euler::sin((fy - fx) * 0.024f + time() * 1.5f));
                break;
            }

            case warp::ripples: {
                dx = m_amplitude * euler::sin(fy * 0.075f * m_frequency + time() * 3.5f);
                dy = (m_amplitude * 0.5f) * euler::cos(fx * 0.055f * m_frequency + time() * 2.2f);
                break;
            }

            case warp::swirl: {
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

            case warp::wobble: {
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

            return sample_clamped(m_source_buffer, {w, h}, static_cast <int>(fx + dx), static_cast <int>(fy + dy));
        });
    }
}

namespace {
const registration card{{
    .number = 46,
    .name = "Image Warp",
    .summary = "Scenes warped like liquid rubber",
    .original_file = "the gallery's own, after distort.cpp (retro-demoeffects)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "x' = x + Δx(x,y,t); y' = y + Δy(x,y,t); fb[y, x] = src[y', x']",
    .description = "Each pixel shows the scene's pixel at a place moved by sums of moving sine waves, so the "
                   "scene warps like liquid rubber, ripples, swirls or wobbles.",
    .controls_hint = "Space: Next Warp | M: Scene Image | +/-: Amplitude | Up/Down: Frequency | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <image_warp_effect>();
    }}};
} // namespace

} // namespace demoscene
