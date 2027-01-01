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

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Macroblock Pixelation & Decimation Dissolve Transitions.
 *
 * Origin: the gallery's own, not a port, after PIXELATE.PAS by Bas van Gaalen (Holland, 1994) & Pierre-Jean Turpeau.
 *
 * Demonstrates:
 * - Macroblock decimation from fine 1x1 pixels to coarse 64x64 mosaic blocks.
 * - Seamless demoscene transitions between 4 procedural high-detail scenes:
 *   1. Copper bars with embossed demoscene logo and starfield.
 *   2. Polar psychedelic plasma / hypnotic tunnel.
 *   3. 3D perspective checkered floor with floating glass orb.
 *   4. Cosmic nebula with pulsing galactic core.
 * - Authentic top-left pixel block sampling vs centered vs area-averaged sampling.
 * - Dynamic animated pixelation breathing and discrete power-of-2 stepping (2, 4, 8, 16, 32, 64).
 */
class pixelate_effect final : public canvas_effect {
public:
    pixelate_effect();

    enum class Mode {
        AutoTransition = 0,
        SineBreathe,
        SteppedPowers,
        AnisotropicDecimation,
        Count
    };

    enum class SampleMethod {
        TopLeft = 0,  // Authentic PIXELATE.PAS
        Center,
        Average,
        Count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void render_scene(int scene_id, float time, std::uint8_t* dst);
    void apply_pixelation(const std::uint8_t* src, const neutrino::canvas_lock <neutrino::image_kind::indexed>& dst,
                          float block_size_x, float block_size_y);

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8); // the banner
    neutrino::bitmask m_title;  // scene 0's banner, "NEUTRINO", 1x

    // Internal full-resolution offscreen backbuffer for the source scene (320x200)
    std::array <std::uint8_t, screen_pixel_count> m_scene_buffer{};

    Mode m_mode = Mode::AutoTransition;
    SampleMethod m_sample_method = SampleMethod::TopLeft;

    int m_current_scene = 0;

    // Transition state
    float m_block_size = 1.0f;
    float m_block_size_y = 1.0f;
    float m_transition_timer = 0.0f;
    bool m_transitioning = false;
    bool m_transition_swap_done = false;

};

} // namespace

pixelate_effect::pixelate_effect()
    : m_title(neutrino::text_mask("NEUTRINO", m_font)) {
    init_palette();
    reset();
}

void pixelate_effect::init_palette() {
    // 0..15: Standard VGA system colors & dark backgrounds
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));          // Black
    canvas().set_palette_color(1, neutrino::color(0, 0, 168));        // Blue
    canvas().set_palette_color(2, neutrino::color(0, 168, 0));        // Green
    canvas().set_palette_color(3, neutrino::color(0, 168, 168));      // Cyan
    canvas().set_palette_color(4, neutrino::color(168, 0, 0));        // Red
    canvas().set_palette_color(5, neutrino::color(168, 0, 168));      // Magenta
    canvas().set_palette_color(6, neutrino::color(168, 84, 0));       // Brown
    canvas().set_palette_color(7, neutrino::color(168, 168, 168));    // Light Gray
    canvas().set_palette_color(8, neutrino::color(84, 84, 84));       // Dark Gray
    canvas().set_palette_color(9, neutrino::color(84, 84, 252));      // Bright Blue
    canvas().set_palette_color(10, neutrino::color(84, 252, 84));     // Bright Green
    canvas().set_palette_color(11, neutrino::color(84, 252, 252));    // Bright Cyan
    canvas().set_palette_color(12, neutrino::color(252, 84, 84));     // Bright Red
    canvas().set_palette_color(13, neutrino::color(252, 84, 252));    // Bright Magenta
    canvas().set_palette_color(14, neutrino::color(252, 252, 84));    // Yellow
    canvas().set_palette_color(15, neutrino::color(252, 252, 252));   // White

    // 16..79: Copper / Fiery Red-Orange-Gold Ramp (64 colors)
    set_palette_gradient(canvas(), {{16, {0, 0, 0}}, {36, {212, 29, 0}}, {37, {220, 31, 0}}, {63, {255, 208, 40}},
                                    {64, {255, 212, 50}}, {79, {255, 255, 255}}});

    // 80..143: Electric Blue-Cyan-White Cosmic Ramp (64 colors)
    set_palette_gradient(canvas(), {{80, {0, 0, 40}}, {111, {39, 177, 252}}, {112, {43, 181, 255}},
                                    {143, {255, 255, 255}}});

    // 144..207: Emerald Neon Ramp (64 colors)
    set_palette_curve(canvas(), 144, 207, power_ramp{{160.0f, 2.0f}, {255.0f}, {200.0f}});

    // 208..255: Metallic Chrome / Grayscale Ramp (48 colors)
    set_palette_gradient(canvas(), {{208, {0, 0, 0}}, {255, {255, 255, 255}}});
}

void pixelate_effect::reset() {
    reset_time();
    m_transition_timer = 0.0f;
    m_transitioning = false;
    m_transition_swap_done = false;
    m_block_size = 1.0f;
    m_block_size_y = 1.0f;
}

void pixelate_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Handle user inputs
    if (in.pressed(neutrino::key::space)) {
        if (!m_transitioning) {
            m_transitioning = true;
            m_transition_swap_done = false;
            m_transition_timer = 0.0f;
        }
    }

    if (in.pressed(neutrino::key::m)) {
        m_mode = cycle(m_mode, Mode::Count);
    }

    if (in.pressed(neutrino::key::s)) {
        m_sample_method = cycle(m_sample_method, SampleMethod::Count);
    }

    if (in.pressed(neutrino::key::left)) {
        m_current_scene = cycle(m_current_scene, 4, -1);
    }
    if (in.pressed(neutrino::key::right)) {
        m_current_scene = cycle(m_current_scene, 4);
    }

    // Update Pixelation State based on active Mode
    switch (m_mode) {
    case Mode::AutoTransition: {
        constexpr float hold_time = 3.5f;
        constexpr float ramp_time = 1.2f;

        if (!m_transitioning) {
            m_block_size = 1.0f;
            m_block_size_y = 1.0f;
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
                m_block_size = 1.0f + 47.0f * (t * t);
            } else if (m_transition_timer < ramp_time * 2.0f) {
                // Midpoint: swap scene if not yet done
                if (!m_transition_swap_done) {
                    m_current_scene = cycle(m_current_scene, 4);
                    m_transition_swap_done = true;
                }
                // Ramping down: 48.0 -> 1.0
                const float t = (m_transition_timer - ramp_time) / ramp_time;
                const float inv_t = 1.0f - t;
                m_block_size = 1.0f + 47.0f * (inv_t * inv_t);
            } else {
                m_block_size = 1.0f;
                m_transitioning = false;
                m_transition_timer = 0.0f;
            }
            m_block_size_y = m_block_size;
        }
        break;
    }

    case Mode::SineBreathe: {
        const float wave = 0.5f + 0.5f * euler::sin(time() * 2.0f);
        m_block_size = 1.0f + 24.0f * (wave * wave);
        m_block_size_y = m_block_size;
        break;
    }

    case Mode::SteppedPowers: {
        // Discrete power of 2 stepping (1, 2, 4, 8, 16, 32, 64)
        static constexpr float steps[] = {1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f};
        constexpr std::size_t step_count = sizeof(steps) / sizeof(steps[0]);
        const std::size_t step_idx = static_cast <std::size_t>(time() * 2.0f) % step_count;
        m_block_size = steps[step_idx];
        m_block_size_y = m_block_size;
        break;
    }

    case Mode::AnisotropicDecimation: {
        m_block_size = 1.0f + 28.0f * (0.5f + 0.5f * euler::sin(time() * 1.8f));
        m_block_size_y = 1.0f + 8.0f * (0.5f + 0.5f * euler::cos(time() * 2.4f));
        break;
    }

    default:
        break;
    }
}

void pixelate_effect::render_scene(int scene_id, float time, std::uint8_t* dst) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    const pixel_rows rows(std::span <std::uint8_t>(dst, screen_pixel_count), w);

    switch (scene_id) {
    // ------------------------------------------------------------------------
    // Scene 0: Copper Bars & Logo with Twinkling Starfield
    // ------------------------------------------------------------------------
    case 0: {
        // Starfield background
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            // Pseudorandom static hash
            const std::uint32_t hash =
                (static_cast <std::uint32_t>(x) * 12345u) ^ (static_cast <std::uint32_t>(y) * 67891u);
            if ((hash % 1000u) < 4u) {
                // Each star's phase, a thousandth of a radian at most off its hash's, kept small
                // so that the time still moves it
                const float phase = static_cast <float>(hash % 6283u) * 0.001f;
                const float twinkle = 0.5f + 0.5f * euler::sin(time * 6.0f + phase);
                return static_cast <std::uint8_t>(208 + static_cast <int>(twinkle * 45.0f));
            }
            return 0; // Black
        });

        // Copper gradient sine ribbons
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast <float>(y);
            const float wave1 = euler::sin(fy * 0.05f + time * 3.0f);
            const float wave2 = euler::cos(fy * 0.08f - time * 2.0f);
            const float copper_val = 0.5f + 0.5f * (wave1 * 0.6f + wave2 * 0.4f);
            const std::uint8_t copper_col = static_cast <std::uint8_t>(16 + static_cast <int>(copper_val * 60.0f));

            if (copper_val > 0.4f) {
                for (int x = 40; x < 280; ++x) {
                    const float fx = static_cast <float>(x);
                    const float bar_sine = euler::sin(fx * 0.03f + time * 4.0f) * 12.0f;
                    if (euler::abs(fy - (100.0f + bar_sine)) < 36.0f) {
                        dst[y * w + x] = copper_col;
                    }
                }
            }
        }

        // Render "NEUTRINO" 3D Embossed Banner: each pixel of the title a 3x3 block
        constexpr int scale = 3;
        const int title_px = (w - m_title.width() * scale) / 2;
        constexpr int title_py = 88;
        auto put_block = [dst](int bx, int by, std::uint8_t color) {
            for (int sy = 0; sy < scale; ++sy) {
                for (int sx = 0; sx < scale; ++sx) {
                    const int px = bx + sx;
                    const int py = by + sy;
                    if (px >= 0 && px < w && py >= 0 && py < h) {
                        dst[py * w + px] = color;
                    }
                }
            }
        };

        // Drop shadow, then the chrome letters over it
        for (int gy = 0; gy < m_title.height(); ++gy) {
            for (int gx = 0; gx < m_title.width(); ++gx) {
                if (m_title.get(gx, gy)) {
                    put_block(title_px + gx * scale + 3, title_py + gy * scale + 3, 0);
                }
            }
        }
        for (int gy = 0; gy < m_title.height(); ++gy) {
            const std::uint8_t chrome_col = static_cast <std::uint8_t>(208 + (gy * 5));
            for (int gx = 0; gx < m_title.width(); ++gx) {
                if (m_title.get(gx, gy)) {
                    put_block(title_px + gx * scale, title_py + gy * scale, chrome_col);
                }
            }
        }
        break;
    }

    // ------------------------------------------------------------------------
    // Scene 1: Polar Psychedelic Plasma / Hypnotic Tunnel
    // ------------------------------------------------------------------------
    case 1: {
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            const float v1 = euler::sin(r * 0.08f - time * 4.0f);
            const float v2 = euler::cos(angle * 5.0f + time * 2.5f);
            const float v3 = euler::sin((d.x() + d.y()) * 0.04f + time * 1.5f);

            const float sum = 0.5f + 0.5f * (v1 * 0.45f + v2 * 0.35f + v3 * 0.20f);
            return static_cast <std::uint8_t>(80 + static_cast <int>(sum * 63.0f));
        });
        break;
    }

    // ------------------------------------------------------------------------
    // Scene 2: 3D Perspective Checkered Floor with Floating Glass Orb
    // ------------------------------------------------------------------------
    case 2: {
        constexpr int horizon_y = 100;

        // Sky twilight gradient
        fill_rows(rows, 0, horizon_y, [](int y) {
            const float t = static_cast <float>(y) / static_cast <float>(horizon_y);
            return static_cast <std::uint8_t>(80 + static_cast <int>(t * 40.0f));
        });

        // Perspective checkered ground floor, scrolling towards the viewer
        const floor_params ground{.horizon = horizon_y, .centre_x = 160, .depth = 160.0f};
        shade_pixels(rows, neutrino::rect{0, horizon_y, w, h - horizon_y},
                     [time, &ground](int x, int y) -> std::uint8_t {
            const floor_point at = floor_uv(x, y, ground);
            const float z = at.depth;
            const float u = at.uv.x();
            const float v = at.uv.y() + time * 3.0f;

            const float fog = euler::clamp(1.0f - (z * 0.04f), 0.1f, 1.0f);
            return checker(u, v)
                ? static_cast <std::uint8_t>(144 + static_cast <int>(fog * 55.0f))
                : static_cast <std::uint8_t>(16 + static_cast <int>(fog * 45.0f));
        });

        // Floating 3D Orb with Shadow and Specular Highlight
        constexpr orbit_params orb_path{.x = {.centre = 160.0f, .amplitude = 60.0f, .rate = 1.6f},
                                        .y = {.centre = 90.0f, .amplitude = 25.0f, .rate = 2.2f,
                                              .shape = wave::cosine}};
        const euler::point2 <float> orb = orbit(time, orb_path);
        constexpr float orb_radius = 34.0f;

        // Floor Shadow
        const euler::point2 <float> shadow{orb.x, 150.0f};
        const euler::vec2 <float> shadow_radii{40.0f, 12.0f};

        // The shadow stays below the horizon
        const int shadow_x0 = static_cast <int>(shadow.x - shadow_radii.x());
        const int shadow_y0 = euler::max(static_cast <int>(shadow.y - shadow_radii.y()), horizon_y);
        const int shadow_x1 = static_cast <int>(shadow.x + shadow_radii.x());
        const int shadow_y1 = static_cast <int>(shadow.y + shadow_radii.y());
        shade_pixels(rows, neutrino::rect{shadow_x0, shadow_y0, shadow_x1 - shadow_x0 + 1, shadow_y1 - shadow_y0 + 1},
                     [&](int x, int y) -> std::optional <std::uint8_t> {
            const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
            if (euler::length_squared((p - shadow) / shadow_radii) <= 1.0f) {
                return static_cast <std::uint8_t>(dst[y * w + x] / 2); // Darken shadow
            }
            return std::nullopt;
        });

        // 3D Sphere Body
        const int orb_x0 = static_cast <int>(orb.x - orb_radius);
        const int orb_y0 = static_cast <int>(orb.y - orb_radius);
        const int orb_x1 = static_cast <int>(orb.x + orb_radius);
        const int orb_y1 = static_cast <int>(orb.y + orb_radius);
        // Light vector (-1, -1, 1) / √3, of unit length, so a normal facing it lights 1
        const euler::vec3 <float> light{-euler::constants <float>::inv_sqrt3, -euler::constants <float>::inv_sqrt3,
                                       euler::constants <float>::inv_sqrt3};
        shade_sphere(rows, neutrino::rect{orb_x0, orb_y0, orb_x1 - orb_x0 + 1, orb_y1 - orb_y0 + 1}, orb,
                     {orb_radius, orb_radius}, [&light](const euler::vec3 <float>& n) {
            const float diff = euler::max(0.0f, euler::dot(n, light));
            // Specular highlight
            const float spec = euler::pow(diff, 12.0f);

            // The shade runs from 0 to 47 and is cut into the ramp's 48 entries in equal
            // bands, so the brightest entry is drawn as widely as the others
            const int chrome_val = static_cast <int>((diff * 35.0f + spec * 12.0f) * (48.0f / 47.0f));
            return static_cast <std::uint8_t>(208 + euler::clamp(chrome_val, 0, 47));
        });
        break;
    }

    // ------------------------------------------------------------------------
    // Scene 3: Deep Space Nebula with Pulsing Galactic Core
    // ------------------------------------------------------------------------
    case 3:
    default: {
        shade_pixels(rows, [time](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            // Spiral galactic arms
            const float spiral = euler::sin(angle * 2.0f - (r * 0.05f) + time * 1.8f);
            const float pulse = 0.5f + 0.5f * euler::sin(time * 3.0f);
            const float core = euler::max(0.0f, 1.0f - (r / (60.0f + pulse * 15.0f)));

            const float glow = euler::saturate(core * 1.5f + spiral * 0.35f);
            return static_cast <std::uint8_t>(16 + static_cast <int>(glow * 63.0f));
        });
        break;
    }
    }
}

void pixelate_effect::apply_pixelation(const std::uint8_t* src,
                                       const neutrino::canvas_lock <neutrino::image_kind::indexed>& dst,
                                       float block_size_x, float block_size_y) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    // Fast-path: 1:1 crisp source copy
    if (block_size_x <= 1.05f && block_size_y <= 1.05f) {
        copy_rows(dst, std::span <const std::uint8_t>(src, screen_pixel_count));
        return;
    }

    const int bx = euler::max(1, static_cast <int>(block_size_x));
    const int by = euler::max(1, static_cast <int>(block_size_y));

    // Each macroblock in one colour, sampled from its pixels of the source
    shade_blocks(dst, neutrino::dim{bx, by}, [&](int x0, int y0) -> std::uint8_t {
        const int x1 = euler::min(w, x0 + bx);
        const int y1 = euler::min(h, y0 + by);

        switch (m_sample_method) {
        case SampleMethod::TopLeft:
            // Authentic PIXELATE.PAS: mem[u_vidseg:(j*z)*320 + i*z]
            return src[y0 * w + x0];

        case SampleMethod::Center: {
            const int cx = (x0 + x1) / 2;
            const int cy = (y0 + y1) / 2;
            return src[cy * w + cx];
        }

        case SampleMethod::Average: {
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
    // 1. Render the high-resolution source scene into m_scene_buffer
    render_scene(m_current_scene, time(), m_scene_buffer.data());

    // 2. Apply mosaic macroblock decimation to the VGA canvas
    WITH_PIXELS(canvas(), px) {
        apply_pixelation(m_scene_buffer.data(), px, m_block_size, m_block_size_y);
    }

    // 3. Render HUD overlay on canvas
    // Mode name
    std::string_view mode_str = "Auto Transition";
    if (m_mode == Mode::SineBreathe) mode_str = "Sine Breathe";
    else if (m_mode == Mode::SteppedPowers) mode_str = "Stepped 2^n";
    else if (m_mode == Mode::AnisotropicDecimation) mode_str = "Anisotropic";

    // Sample method
    std::string_view sample_str = "Top-Left (1994)";
    if (m_sample_method == SampleMethod::Center) sample_str = "Center";
    else if (m_sample_method == SampleMethod::Average) sample_str = "Average";

    char buf[64];
    std::snprintf(buf, sizeof(buf), "Block: %4.1fx%4.1f | %s | %s", m_block_size, m_block_size_y, mode_str.data(),
                  sample_str.data());
    canvas().draw_text(4, 188, buf, 15);
}

namespace {
const registration card{{
    .number = 39,
    .name = "Mosaic Pixelation & Decimation",
    .summary = "Scenes dissolving through mosaics",
    .original_file = "PIXELATE.PAS (Bas van Gaalen, 1994)",
    .author = "Bas van Gaalen & Pierre-Jean Turpeau",
    .math_formula = "c = scene[(j·z)·W + i·z]; block[y, x] = c (z = 1..64)",
    .description = "Macroblock mosaic decimation dissolving between 4 procedural demoscene scenes with authentic 1994 "
                   "VGA sampling.",
    .controls_hint = "Space: Trigger Transition | M: Mode | S: Sample Method | Left/Right: Scene",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <pixelate_effect>();
    }}};
} // namespace

} // namespace demoscene
