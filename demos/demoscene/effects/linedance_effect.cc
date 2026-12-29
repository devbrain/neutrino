#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <vector>
#include <euler/vector/vector.hh>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Dynamic Vector Line Dancing, Harmonic Spring Chains & Kaleidoscopic Ribbons.
 *
 * Origin: Classic demoscene vector effect (Johan Gardhage / linedance3.cpp).
 *
 * Demonstrates:
 * - 180-node harmonic damped spring chain: P_i = (P_i + P_{i-1}) / (2 + k/N).
 * - Multi-frequency Lissajous orbital driving attractor.
 * - 4-way and 8-way kaleidoscopic planar mirror symmetry.
 * - CRT phosphor persistence decay and luminous line rasterization.
 */
class linedance_effect final : public effect_base {
public:
    linedance_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the trails' decay and the lines.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    static constexpr size_t chain_nodes = 180;
    std::vector<euler::vec2<float>> m_points;

    int m_mode = 0;          // 0 = 4-Way Kaleidoscope, 1 = 8-Way Mandala, 2 = Dual Ribbon DNA
    int m_theme = 0;         // 0 = Electric Cyan, 1 = Sunset Flame, 2 = Aurora Emerald, 3 = Amiga Copper
    bool m_motion_blur = true;

    float m_damping = 0.85f;
    float m_time = 0.0f;
};

} // namespace

linedance_effect::linedance_effect()
    : m_points(chain_nodes, euler::vec2<float>{160.0f, 100.0f})
{
    reset();
}

void linedance_effect::reset() {
    m_canvas.clear(0);
    init_palette();
    for (auto& p : m_points) {
        p = {160.0f, 100.0f};
    }
    m_damping = 0.85f;
    m_motion_blur = true;
    m_time = 0.0f;
}

void linedance_effect::init_palette() {
    m_canvas.set_palette_color(0, neutrino::from_vga6(0, 0, 0)); // Void black

    switch (m_theme) {
    case 0: { // Electric Neon Cyan / Blue
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                           neutrino::color(static_cast<uint8_t>(u * 40.0f),
                                                           static_cast<uint8_t>(40.0f + u * 180.0f),
                                                           static_cast<uint8_t>(80.0f + u * 175.0f)));
            } else {
                const float u = (t - 0.6f) / 0.4f;
                m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                           neutrino::color(static_cast<uint8_t>(40.0f + u * 215.0f), 255, 255));
            }
        }
        break;
    }
    case 1: { // Sunset Flare / Magma Orange
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                       neutrino::color(static_cast<uint8_t>(std::min(255.0f, t * 300.0f)),
                                                       static_cast<uint8_t>(t * t * 210.0f),
                                                       static_cast<uint8_t>(t * t * t * 80.0f)));
        }
        break;
    }
    case 2: { // Aurora Emerald Phosphor
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f;
            m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                       neutrino::color(static_cast<uint8_t>(t * t * 80.0f),
                                                       static_cast<uint8_t>(40.0f + t * 215.0f),
                                                       static_cast<uint8_t>(60.0f + t * 160.0f)));
        }
        break;
    }
    case 3: { // Amiga Copper Rainbow
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast<float>(i) / 255.0f * 6.0f;
            const int seg = static_cast<int>(t);
            const float f = t - static_cast<float>(seg);
            const uint8_t q = static_cast<uint8_t>(f * 255.0f);
            const uint8_t p = 255 - q;

            switch (seg % 6) {
            case 0: m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(255, q, 0)); break;
            case 1: m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(p, 255, 0)); break;
            case 2: m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(0, 255, q)); break;
            case 3: m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(0, p, 255)); break;
            case 4: m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(q, 0, 255)); break;
            default:m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(255, 0, p)); break;
            }
        }
        break;
    }
    }
}

void linedance_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());
    m_time += dt_sec * 2.0f;

    if (in.pressed(neutrino::key::space)) {
        m_mode = (m_mode + 1) % 3;
    }

    if (in.pressed(neutrino::key::a)) {
        m_motion_blur = !m_motion_blur;
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = (m_theme + 1) % 4;
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.held(neutrino::key::equals) || in.held(neutrino::key::kp_plus)) {
        m_damping = std::min(1.8f, m_damping + 0.5f * dt_sec);
    }
    if (in.held(neutrino::key::minus) || in.held(neutrino::key::kp_minus)) {
        m_damping = std::max(0.2f, m_damping - 0.5f * dt_sec);
    }

    // Lissajous multi-harmonic orbital head
    constexpr float pi = static_cast<float>(std::numbers::pi);
    const float aa = m_time / 1.37f;
    const float rx = std::abs(std::sin(std::sin(m_time / 4.1f) * pi) * 90.0f) + 12.0f;
    const float ry = std::abs(std::cos(std::cos(m_time / 1.3f) * pi) * 90.0f) + 12.0f;
    const float xx = std::cos(std::cos(m_time / 2.0f) * pi) * rx;
    const float yy = std::sin(std::cos(m_time / 2.7f) * pi) * ry;

    const float hx = 160.0f + xx * std::cos(aa) + yy * std::sin(aa);
    const float hy = 100.0f - xx * std::sin(aa) + yy * std::cos(aa);

    m_points[0] = {hx, hy};

    // Coupled spring relaxation
    const float k = std::sin(m_time / 15.0f) * 0.8f + m_damping;
    for (size_t i = 1; i < chain_nodes; ++i) {
        const float div = 2.0f + k / static_cast<float>(chain_nodes);
        m_points[i] = (m_points[i] + m_points[i - 1]) / div;
    }

    for (int i = m_frames.advance(dt); i > 0; --i) {
        draw_frame();
    }
}

void linedance_effect::draw_frame() {
    // 1. CRT Phosphor Decay or Clear
    if (m_motion_blur) {
        WITH_PIXELS(m_canvas, px) {
            for (int y = 0; y < px.height(); ++y) {
                for (uint8_t& p : px.row(y)) {
                    p = static_cast<uint8_t>((static_cast<uint32_t>(p) * 220) >> 8);
                }
            }
        }
    } else {
        m_canvas.clear(0);
    }

    WITH_PIXELS(m_canvas, px) {
        // Bresenham line drawing helper
        auto draw_line = [&px](int x0, int y0, int x1, int y1, uint8_t col) {
            int dx = std::abs(x1 - x0);
            int sx = x0 < x1 ? 1 : -1;
            int dy = -std::abs(y1 - y0);
            int sy = y0 < y1 ? 1 : -1;
            int err = dx + dy;

            while (true) {
                if (x0 >= 0 && x0 < screen_width && y0 >= 0 && y0 < screen_height) {
                    uint8_t& p = px.row(y0)[static_cast<size_t>(x0)];
                    p = std::max(p, col);
                }
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        };

        // 2. Render symmetric lines along the spring chain
        constexpr int w = screen_width;
        constexpr int h = screen_height;

        for (size_t i = 1; i < chain_nodes; ++i) {
            const int x1 = std::clamp(static_cast<int>(m_points[i].x()), 0, w - 1);
            const int y1 = std::clamp(static_cast<int>(m_points[i].y()), 0, h - 1);
            const int x2 = std::clamp(static_cast<int>(m_points[i - 1].x()), 0, w - 1);
            const int y2 = std::clamp(static_cast<int>(m_points[i - 1].y()), 0, h - 1);

            // Color graded along chain nodes: head is bright 254, tail fades to 67
            const uint8_t col = static_cast<uint8_t>(255 - (i * 190) / chain_nodes);

            if (m_mode == 0) { // 4-Way Kaleidoscope Mirror Symmetry
                draw_line(x1, y1, x2, y2, col);
                draw_line(x1, (h - 1) - y1, x2, (h - 1) - y2, col);
                draw_line((w - 1) - x1, y1, (w - 1) - x2, y2, col);
                draw_line((w - 1) - x1, (h - 1) - y1, (w - 1) - x2, (h - 1) - y2, col);
            } else if (m_mode == 1) { // 8-Way Octagonal Mandala
                draw_line(x1, y1, x2, y2, col);
                draw_line(x1, (h - 1) - y1, x2, (h - 1) - y2, col);
                draw_line((w - 1) - x1, y1, (w - 1) - x2, y2, col);
                draw_line((w - 1) - x1, (h - 1) - y1, (w - 1) - x2, (h - 1) - y2, col);

                // Diagonal transpose mapping
                const int tx1 = std::clamp(160 + (y1 - 100), 0, w - 1);
                const int ty1 = std::clamp(100 + (x1 - 160) * 100 / 160, 0, h - 1);
                const int tx2 = std::clamp(160 + (y2 - 100), 0, w - 1);
                const int ty2 = std::clamp(100 + (x2 - 160) * 100 / 160, 0, h - 1);

                draw_line(tx1, ty1, tx2, ty2, static_cast<uint8_t>(col * 3 / 4));
                draw_line((w - 1) - tx1, (h - 1) - ty1, (w - 1) - tx2, (h - 1) - ty2,
                          static_cast<uint8_t>(col * 3 / 4));
            } else { // Dual Ribbon Cross-Wave
                draw_line(x1, y1, x2, y2, col);
                draw_line((w - 1) - x1, (h - 1) - y1, (w - 1) - x2, (h - 1) - y2, col);
                // Connecting cross struts every 8 nodes
                if (i % 8 == 0) {
                    draw_line(x1, y1, (w - 1) - x1, (h - 1) - y1, static_cast<uint8_t>(col / 2));
                }
            }
        }
    }
}

void linedance_effect::render(const neutrino::rect& viewport) {
    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 35,
    .name = "Kaleidoscope Line Dance",
    .original_file = "linedance3.cpp (Johan Gardhage, 1990s Demoresearch)",
    .author = "Johan Gardhage",
    .math_formula = "P_i = (P_i + P_{i-1}) / (2 + k/N); Sym: (x, y), (W-x, y), (x, H-y), (W-x, H-y)",
    .description = "Coupled harmonic spring chain driven by Lissajous orbits with 4-way kaleidoscopic mirror symmetry.",
    .controls_hint = "Space: Symmetry Mode | +/-: Damping/Elasticity | A: Motion Blur | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<linedance_effect>();
    }}};
} // namespace

} // namespace demoscene
