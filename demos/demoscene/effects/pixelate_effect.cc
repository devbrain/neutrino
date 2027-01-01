#include "../gallery/backdrops/mosaic_scenes.hh"
#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A mosaic: the picture cut into blocks of one colour each, the blocks growing and
 *        shrinking to dissolve one scene into the next.
 *
 * Each frame draws the scene whole into a buffer, then cuts the screen into blocks of bx by by
 * pixels from its top left and fills each block with one colour of the buffer: its top left
 * pixel's, as PIXELATE.PAS takes it, its middle pixel's, or the mean of its pixels' palette
 * indices. A block of one pixel copies the buffer as it is. In the transition mode a scene holds
 * for 3.5 s, then the block grows from 1 to 48 pixels over 1.2 s, as the square of the time,
 * the next scene takes its place, and the block shrinks back over 1.2 s. The other modes breathe
 * the block with a sine, step it through 1, 2, 4 up to 64 and back, a step each half second, or
 * change its width and height apart. The four scenes are a title over copper bars and stars, a
 * plasma of rings and five spokes, a checker floor under a shaded ball, and a two-armed spiral
 * round a pulsing glow.
 *
 * After: the gallery's own, after the idea of PIXELATE.PAS (Bas van Gaalen) and pixelate
 * (Pierre-Jean Turpeau, oldskewlish); not a translation.
 * Space starts a transition, M changes the mode, S the sampling, Left and Right the scene.
 */
class pixelate_effect final : public canvas_effect {
public:
    pixelate_effect();

    enum class mode {
        auto_transition = 0,
        breathing,
        powers_of_two,
        separate_axes,
        count
    };

    enum class sample {
        top_left = 0,  // PIXELATE.PAS's
        centre,
        average,
        count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void apply_pixelation(std::span <const std::uint8_t> src,
                          const neutrino::canvas_lock <neutrino::image_kind::indexed>& dst, float block_size_x,
                          float block_size_y);

    mosaic_scenes m_scenes;
    // The scene, drawn whole before the blocks are taken from it
    std::array <std::uint8_t, screen_pixel_count> m_scene_buffer{};

    mode m_mode = mode::auto_transition;
    sample m_sample = sample::top_left;

    mosaic_scene m_scene = mosaic_scene::copper_title;

    // Transition state
    float m_block_width = 1.0f;
    float m_block_height = 1.0f;
    float m_transition_timer = 0.0f;
    bool m_transitioning = false;
    bool m_transition_swap_done = false;
};

} // namespace

pixelate_effect::pixelate_effect() {
    set_mosaic_palette(canvas());
    reset();
}

void pixelate_effect::reset() {
    reset_time();
    m_transition_timer = 0.0f;
    m_transitioning = false;
    m_transition_swap_done = false;
    m_block_width = 1.0f;
    m_block_height = 1.0f;
}

void pixelate_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        if (!m_transitioning) {
            m_transitioning = true;
            m_transition_swap_done = false;
            m_transition_timer = 0.0f;
        }
    }

    if (in.pressed(neutrino::key::m)) {
        m_mode = cycle(m_mode, mode::count);
    }

    if (in.pressed(neutrino::key::s)) {
        m_sample = cycle(m_sample, sample::count);
    }

    if (in.pressed(neutrino::key::left)) {
        m_scene = cycle(m_scene, mosaic_scene::count, -1);
    }
    if (in.pressed(neutrino::key::right)) {
        m_scene = cycle(m_scene, mosaic_scene::count);
    }

    // The block size the mode gives
    switch (m_mode) {
    case mode::auto_transition: {
        constexpr float hold_time = 3.5f;
        constexpr float ramp_time = 1.2f;

        if (!m_transitioning) {
            m_block_width = 1.0f;
            m_block_height = 1.0f;
            m_transition_timer += delta;
            if (m_transition_timer >= hold_time) {
                m_transitioning = true;
                m_transition_swap_done = false;
                m_transition_timer = 0.0f;
            }
        } else {
            m_transition_timer += delta;
            if (m_transition_timer < ramp_time) {
                // Ramping up: 1.0 -> 48.0
                const float t = m_transition_timer / ramp_time;
                m_block_width = 1.0f + 47.0f * (t * t);
            } else if (m_transition_timer < ramp_time * 2.0f) {
                // Midpoint: swap scene if not yet done
                if (!m_transition_swap_done) {
                    m_scene = cycle(m_scene, mosaic_scene::count);
                    m_transition_swap_done = true;
                }
                // Ramping down: 48.0 -> 1.0
                const float t = (m_transition_timer - ramp_time) / ramp_time;
                const float inv_t = 1.0f - t;
                m_block_width = 1.0f + 47.0f * (inv_t * inv_t);
            } else {
                m_block_width = 1.0f;
                m_transitioning = false;
                m_transition_timer = 0.0f;
            }
            m_block_height = m_block_width;
        }
        break;
    }

    case mode::breathing: {
        const float wave = 0.5f + 0.5f * euler::sin(time() * 2.0f);
        m_block_width = 1.0f + 24.0f * (wave * wave);
        m_block_height = m_block_width;
        break;
    }

    case mode::powers_of_two: {
        // Discrete power of 2 stepping (1, 2, 4, 8, 16, 32, 64)
        static constexpr float steps[] = {1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f};
        constexpr std::size_t step_count = sizeof(steps) / sizeof(steps[0]);
        const std::size_t step_idx = static_cast <std::size_t>(time() * 2.0f) % step_count;
        m_block_width = steps[step_idx];
        m_block_height = m_block_width;
        break;
    }

    case mode::separate_axes: {
        m_block_width = 1.0f + 28.0f * (0.5f + 0.5f * euler::sin(time() * 1.8f));
        m_block_height = 1.0f + 8.0f * (0.5f + 0.5f * euler::cos(time() * 2.4f));
        break;
    }

    default:
        break;
    }
}

void pixelate_effect::apply_pixelation(std::span <const std::uint8_t> src,
                                       const neutrino::canvas_lock <neutrino::image_kind::indexed>& dst,
                                       float block_size_x, float block_size_y) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    // Blocks of one pixel: the scene as it is
    if (block_size_x <= 1.05f && block_size_y <= 1.05f) {
        copy_rows(dst, src);
        return;
    }

    const int bx = euler::max(1, static_cast <int>(block_size_x));
    const int by = euler::max(1, static_cast <int>(block_size_y));

    // Each macroblock in one colour, sampled from its pixels of the source
    shade_blocks(dst, neutrino::dim{bx, by}, [&](int x0, int y0) -> std::uint8_t {
        const int x1 = euler::min(w, x0 + bx);
        const int y1 = euler::min(h, y0 + by);

        switch (m_sample) {
        case sample::top_left:
            // PIXELATE.PAS's: mem[u_vidseg:(j*z)*320 + i*z]
            return src[y0 * w + x0];

        case sample::centre: {
            const int cx = (x0 + x1) / 2;
            const int cy = (y0 + y1) / 2;
            return src[cy * w + cx];
        }

        case sample::average: {
            std::uint32_t sum = 0;
            std::uint32_t count = 0;
            for (int py = y0; py < y1; ++py) {
                for (int px = x0; px < x1; ++px) {
                    sum += src[py * w + px];
                    ++count;
                }
            }
            return static_cast <std::uint8_t>(sum / count);   // a block holds a pixel at least
        }

        default:
            return src[y0 * w + x0];
        }
    });
}

void pixelate_effect::draw() {
    m_scenes.draw(m_scene, time(), m_scene_buffer);

    WITH_PIXELS(canvas(), px) {
        apply_pixelation(m_scene_buffer, px, m_block_width, m_block_height);
    }

    // The block size, the mode and the sampling, at the bottom
    std::string_view mode_str = "Auto Transition";
    if (m_mode == mode::breathing) mode_str = "Sine Breathe";
    else if (m_mode == mode::powers_of_two) mode_str = "Stepped 2^n";
    else if (m_mode == mode::separate_axes) mode_str = "Anisotropic";

    std::string_view sample_str = "Top-Left (1994)";
    if (m_sample == sample::centre) sample_str = "Center";
    else if (m_sample == sample::average) sample_str = "Average";

    char buf[64];
    std::snprintf(buf, sizeof(buf), "Block: %4.1fx%4.1f | %s | %s", m_block_width, m_block_height, mode_str.data(),
                  sample_str.data());
    canvas().draw_text(4, 188, buf, 15);
}

namespace {
const registration card{{
    .number = 39,
    .name = "Mosaic Pixelation & Decimation",
    .summary = "Scenes dissolving through mosaics",
    .original_file = "the gallery's own, after PIXELATE.PAS (1994) & pixelate (oldskewlish, 2018)",
    .author = "the gallery, after Bas van Gaalen & Pierre-Jean Turpeau",
    .math_formula = "c = scene[(j·z)·W + i·z]; block[y, x] = c (z = 1..64)",
    .description = "The gallery's own mosaic: four scenes cut into blocks of one colour, which grow and shrink to "
                   "dissolve one scene into the next.",
    .controls_hint = "Space: Trigger Transition | M: Mode | S: Sample Method | Left/Right: Scene",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <pixelate_effect>();
    }}};
} // namespace

} // namespace demoscene
