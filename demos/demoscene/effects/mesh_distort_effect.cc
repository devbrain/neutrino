#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/font.hh>
#include <array>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief 2D Sine Mesh Texture Distortion & Rubber-Sheet Deform.
 *
 * Origin: distort.cpp & distortlogo.cpp by Johan Gardhage (Demoresearch).
 *
 * Demonstrates:
 * - Real-time 2D non-linear displacement coordinate mapping: (x', y') = (x + dx(x, y, t), y + dy(x, y, t)).
 * - 4 distortion engines:
 *   1. Liquid Rubber Sheet (authentic compound harmonic field from distort.cpp).
 *   2. Underwater Flag Ripple (drifting horizontal and vertical sine waves).
 *   3. Swirling Polar Vortex (rotational twist around moving focal center).
 *   4. CRT Barrel & TV Sync Wobble (scanline jitter and magnetic tube distortion).
 * - Rich procedural demoscene background scenes.
 */
class mesh_distort_effect final : public effect_base {
public:
    mesh_distort_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

    enum class DistortMode {
        LiquidRubber = 0,
        UnderwaterFlag,
        PolarVortex,
        CrtWobble,
        Count
    };

private:
    void reset();
    void init_palette();
    void render_source_scene(int scene_id, uint8_t* dst);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    // Internal 320x200 pristine source scene buffer
    std::array<uint8_t, screen_pixel_count> m_source_buffer{};

    // Scene 0's title lines, the BIOS font at 3x, as pixel masks
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::bitmask m_title;
    neutrino::bitmask m_subtitle;

    DistortMode m_distort_mode = DistortMode::LiquidRubber;
    int m_scene_id = 0; // 0=Copper Logo, 1=Checker Horizon, 2=Cyber Grid

    float m_amplitude = 18.0f;
    float m_frequency = 1.0f;
    float m_time = 0.0f;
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
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0)); // Black

    // 1..63: Copper / Amber Metallic Ramp
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(std::min(255.0f, t * 290.0f));
        const uint8_t g = static_cast<uint8_t>(t * 190.0f);
        const uint8_t b = static_cast<uint8_t>(t * t * 80.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
    }

    // 64..127: Cyber Neon Cyan & Blue Ramp
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(t * t * 60.0f);
        const uint8_t g = static_cast<uint8_t>(40.0f + t * 215.0f);
        const uint8_t b = static_cast<uint8_t>(100.0f + t * 155.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(64 + i), neutrino::color(r, g, b));
    }

    // 128..191: Magenta / Violet Laser Ramp
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(80.0f + t * 175.0f);
        const uint8_t g = static_cast<uint8_t>(t * t * 80.0f);
        const uint8_t b = static_cast<uint8_t>(std::min(255.0f, 120.0f + t * 135.0f));
        m_canvas.set_palette_color(static_cast<uint8_t>(128 + i), neutrino::color(r, g, b));
    }

    // 192..255: Chrome & Diamond White Ramp
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t val = static_cast<uint8_t>(t * 255.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(192 + i), neutrino::color(val, val, val));
    }
}

void mesh_distort_effect::reset() {
    m_canvas.clear(0);
    m_amplitude = 18.0f;
    m_frequency = 1.0f;
    m_time = 0.0f;
}

void mesh_distort_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec;

    if (in.pressed(neutrino::key::space)) {
        m_distort_mode = static_cast<DistortMode>((static_cast<int>(m_distort_mode) + 1) % static_cast<int>(DistortMode::Count));
    }

    if (in.pressed(neutrino::key::m)) {
        m_scene_id = (m_scene_id + 1) % 3;
        render_source_scene(m_scene_id, m_source_buffer.data());
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.held(neutrino::key::equals) || in.held(neutrino::key::kp_plus)) {
        m_amplitude = std::min(40.0f, m_amplitude + 15.0f * dt_sec);
    }
    if (in.held(neutrino::key::minus) || in.held(neutrino::key::kp_minus)) {
        m_amplitude = std::max(2.0f, m_amplitude - 15.0f * dt_sec);
    }

    if (in.held(neutrino::key::up))   m_frequency = std::min(2.5f, m_frequency + 0.8f * dt_sec);
    if (in.held(neutrino::key::down)) m_frequency = std::max(0.3f, m_frequency - 0.8f * dt_sec);
}

void mesh_distort_effect::render_source_scene(int scene_id, uint8_t* dst) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    switch (scene_id) {
    // ------------------------------------------------------------------------
    // Scene 0: Classic Copper Logo with Drop Shadow
    // ------------------------------------------------------------------------
    case 0: {
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast<float>(y);
            const float copper = std::sin(fy * 0.06f) * 0.5f + 0.5f;
            const uint8_t bg = static_cast<uint8_t>(copper * 25.0f);
            std::memset(dst + y * w, bg, w);
        }

        // Writes the pixels of a text mask into the source buffer in one palette index.
        auto put_text = [dst](const neutrino::bitmask& text, int cx, int cy, uint8_t color) {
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

        // Drop shadow + embossed foreground
        put_text(m_title, (w - m_title.width()) / 2 + 4, 64 + 4, 0);
        put_text(m_title, (w - m_title.width()) / 2, 64, 55);

        put_text(m_subtitle, (w - m_subtitle.width()) / 2 + 4, 104 + 4, 0);
        put_text(m_subtitle, (w - m_subtitle.width()) / 2, 104, 115);
        break;
    }

    // ------------------------------------------------------------------------
    // Scene 1: Perspective Checkered Horizon
    // ------------------------------------------------------------------------
    case 1: {
        constexpr int horizon_y = 95;
        for (int y = 0; y < horizon_y; ++y) {
            const float t = static_cast<float>(y) / static_cast<float>(horizon_y);
            const uint8_t sky_col = static_cast<uint8_t>(64 + static_cast<int>(t * 40.0f));
            std::memset(dst + y * w, sky_col, w);
        }

        for (int y = horizon_y; y < h; ++y) {
            const float dy = static_cast<float>(y - horizon_y + 1);
            const float z = 140.0f / dy;
            for (int x = 0; x < w; ++x) {
                const float dx = static_cast<float>(x - 160);
                const float u = dx * z * 0.08f;
                const float v = z * 0.25f;
                const bool check = ((static_cast<int>(std::floor(u)) ^ static_cast<int>(std::floor(v))) & 1) != 0;
                dst[y * w + x] = check ? 175 : 135;
            }
        }
        break;
    }

    // ------------------------------------------------------------------------
    // Scene 2: Cyber Circuit Grid
    // ------------------------------------------------------------------------
    case 2:
    default: {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const bool grid = (x % 20 == 0 || y % 20 == 0);
                const bool node = (x % 60 == 0 && y % 60 == 0);
                uint8_t col = 70;
                if (grid) col = 105;
                if (node) col = 250;
                dst[y * w + x] = col;
            }
        }
        break;
    }
    }
}

void mesh_distort_effect::render(const neutrino::rect& viewport) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    // The source scene, displaced by a 2D non-linear distortion
    WITH_PIXELS(m_canvas, pixels) {
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast<float>(y);
            const auto row = pixels.row(y);
            for (int x = 0; x < w; ++x) {
                const float fx = static_cast<float>(x);
                float dx = 0.0f;
                float dy = 0.0f;

                switch (m_distort_mode) {
                case DistortMode::LiquidRubber: {
                    // Compound harmonic field from distort.cpp
                    dx = m_amplitude * (std::sin(fx * 0.045f * m_frequency + m_time * 2.5f) +
                                        std::cos((fx + fy) * 0.028f - m_time * 1.8f));
                    dy = m_amplitude * (std::cos(fy * 0.055f * m_frequency - m_time * 2.0f) +
                                        std::sin((fy - fx) * 0.024f + m_time * 1.5f));
                    break;
                }

                case DistortMode::UnderwaterFlag: {
                    dx = m_amplitude * std::sin(fy * 0.075f * m_frequency + m_time * 3.5f);
                    dy = (m_amplitude * 0.5f) * std::cos(fx * 0.055f * m_frequency + m_time * 2.2f);
                    break;
                }

                case DistortMode::PolarVortex: {
                    const float cx = 160.0f + 35.0f * std::sin(m_time * 1.6f);
                    const float cy = 100.0f + 25.0f * std::cos(m_time * 1.9f);
                    const float px = fx - cx;
                    const float py = fy - cy;
                    const float r = std::sqrt(px * px + py * py);
                    const float theta = std::atan2(py, px)
                                        + (m_amplitude * 0.075f) * std::sin(r * 0.045f * m_frequency - m_time * 3.0f);
                    dx = (cx + std::cos(theta) * r) - fx;
                    dy = (cy + std::sin(theta) * r) - fy;
                    break;
                }

                case DistortMode::CrtWobble: {
                    const float scanline_jitter =
                        std::sin(fy * 0.35f * m_frequency + m_time * 14.0f) * (m_amplitude * 0.3f);
                    const float barrel = ((fy - 100.0f) * (fy - 100.0f)) * 0.0006f * m_amplitude;
                    dx = scanline_jitter + std::sin(m_time * 4.5f) * barrel;
                    dy = std::cos(fx * 0.08f * m_frequency + m_time * 3.5f) * (m_amplitude * 0.25f);
                    break;
                }

                default:
                    break;
                }

                const int sx = std::clamp(static_cast<int>(fx + dx), 0, w - 1);
                const int sy = std::clamp(static_cast<int>(fy + dy), 0, h - 1);
                row[static_cast<size_t>(x)] = m_source_buffer[static_cast<size_t>(sy * w + sx)];
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 46,
    .name = "2D Mesh Texture Distortion",
    .original_file = "distort.cpp (Johan Gardhage)",
    .author = "Johan Gardhage",
    .math_formula = "x' = x + Δx(x,y,t); y' = y + Δy(x,y,t); fb[y, x] = src[y', x']",
    .description = "Full-screen non-linear 2D coordinate displacement warping procedural scenes like liquid rubber.",
    .controls_hint = "Space: Distort Engine | M: Scene Image | +/-: Amplitude | Up/Down: Frequency | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<mesh_distort_effect>();
    }}};
} // namespace

} // namespace demoscene
