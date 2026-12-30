#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../raster/lines.hh"
#include "../raster/pixel_passes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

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
class linedance_effect final : public canvas_effect {
public:
    linedance_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the trails' decay and the lines.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();

    static constexpr std::size_t chain_nodes = 180;
    std::vector <euler::vec2 <float>> m_points;

    int m_mode = 0;          // 0 = 4-Way Kaleidoscope, 1 = 8-Way Mandala, 2 = Dual Ribbon DNA
    int m_theme = 0;         // 0 = Electric Cyan, 1 = Sunset Flame, 2 = Aurora Emerald, 3 = Amiga Copper
    bool m_motion_blur = true;

    float m_damping = 0.85f;
    /// The clock, at twice the seconds. Its rates share no period short of years, so it is kept
    /// as a double, whose rounding stays far below a float's step over days, and read as a float.
    double m_time = 0.0;
};

} // namespace

linedance_effect::linedance_effect()
    : m_points(chain_nodes, euler::vec2 <float>{160.0f, 100.0f})
{
    reset();
}

void linedance_effect::reset() {
    canvas().clear(0);
    init_palette();
    for (auto& p : m_points) {
        p = {160.0f, 100.0f};
    }
    m_damping = 0.85f;
    m_motion_blur = true;
    m_time = 0.0;
}

void linedance_effect::init_palette() {
    switch (m_theme) {
    case 0: // Electric Neon Cyan / Blue
        set_palette_gradient(canvas(), {{0, {0, 40, 80}}, {152, {40, 219, 254}}, {153, {40, 255, 255}},
                                        {255, {255, 255, 255}}});
        break;
    case 1: // Sunset Flare / Magma Orange
        set_palette_curve(canvas(), 0, 255, sunset_flame);
        break;
    case 2: // Aurora Emerald Phosphor
        set_palette_curve(canvas(), 0, 255, power_ramp{{80.0f, 2.0f}, {215.0f, 1.0f, 40.0f}, {160.0f, 1.0f, 60.0f}});
        break;
    case 3: // Amiga Copper Rainbow
        set_palette_curve(canvas(), 0, 255, hue_wheel);
        break;
    }
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0)); // Void black
}

void linedance_effect::step(float delta, const neutrino::input_snapshot& in) {
    m_time += static_cast <double>(delta * 2.0f);

    if (in.pressed(neutrino::key::space)) {
        m_mode = cycle(m_mode, 3);
    }

    if (in.pressed(neutrino::key::a)) {
        m_motion_blur = !m_motion_blur;
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_damping = euler::clamp(m_damping + 0.5f * delta * held_plus_minus(in), 0.2f, 1.8f);

    // Lissajous multi-harmonic orbital head
    constexpr float pi = euler::constants <float>::pi;
    const float t = static_cast <float>(m_time);
    const float aa = t / 1.37f;
    const float rx = euler::abs(euler::sin(euler::sin(t / 4.1f) * pi) * 90.0f) + 12.0f;
    const float ry = euler::abs(euler::cos(euler::cos(t / 1.3f) * pi) * 90.0f) + 12.0f;
    const euler::vec2 <float> swing{euler::cos(euler::cos(t / 2.0f) * pi) * rx,
                                   euler::sin(euler::cos(t / 2.7f) * pi) * ry};

    // The swing turned by aa about the screen's centre
    const auto [sin_aa, cos_aa] = euler::sincos(aa);
    m_points[0] = euler::vec2 <float>{160.0f + swing.x() * cos_aa + swing.y() * sin_aa,
                                     100.0f - swing.x() * sin_aa + swing.y() * cos_aa};

    // Coupled spring relaxation
    const float k = euler::sin(t / 15.0f) * 0.8f + m_damping;
    for (std::size_t i = 1; i < chain_nodes; ++i) {
        const float div = 2.0f + k / static_cast <float>(chain_nodes);
        m_points[i] = (m_points[i] + m_points[i - 1]) / div;
    }

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void linedance_effect::draw_frame() {
    // 1. CRT Phosphor Decay or Clear
    if (m_motion_blur) {
        static constexpr index_table decayed = attenuate_table(220, 256);
        WITH_PIXELS(canvas(), px) {
            remap_indices(px, decayed);
        }
    } else {
        canvas().clear(0);
    }

    WITH_PIXELS(canvas(), px) {
        // Bresenham line drawing helper: each pixel the brighter of the line and what is there
        auto draw_line = [&px](int x0, int y0, int x1, int y1, std::uint8_t col) {
            for (const auto p : zingl_line_pixels({x0, y0}, {x1, y1})) {
                if (p.x() >= 0 && p.x() < screen_width && p.y() >= 0 && p.y() < screen_height) {
                    std::uint8_t& pixel = px.row(p.y())[static_cast <std::size_t>(p.x())];
                    pixel = euler::max(pixel, col);
                }
            }
        };

        // 2. Render symmetric lines along the spring chain
        constexpr int w = screen_width;
        constexpr int h = screen_height;

        for (std::size_t i = 1; i < chain_nodes; ++i) {
            const int x1 = static_cast <int>(euler::floor(m_points[i].x()));
            const int y1 = static_cast <int>(euler::floor(m_points[i].y()));
            const int x2 = static_cast <int>(euler::floor(m_points[i - 1].x()));
            const int y2 = static_cast <int>(euler::floor(m_points[i - 1].y()));

            // Color graded along chain nodes: head is bright 254, tail fades to 67
            const std::uint8_t col = static_cast <std::uint8_t>(255 - (i * 190) / chain_nodes);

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

                // Diagonal transpose mapping, the columns scaled onto the rows floored, so each
                // row takes the same share of columns on either side of the centre
                const int tx1 = 160 + (y1 - 100);
                const int ty1 = 100 + static_cast <int>(euler::floor(static_cast <float>((x1 - 160) * 100) / 160.0f));
                const int tx2 = 160 + (y2 - 100);
                const int ty2 = 100 + static_cast <int>(euler::floor(static_cast <float>((x2 - 160) * 100) / 160.0f));

                draw_line(tx1, ty1, tx2, ty2, static_cast <std::uint8_t>(col * 3 / 4));
                draw_line((w - 1) - tx1, (h - 1) - ty1, (w - 1) - tx2, (h - 1) - ty2,
                          static_cast <std::uint8_t>(col * 3 / 4));
            } else { // Dual Ribbon Cross-Wave
                draw_line(x1, y1, x2, y2, col);
                draw_line((w - 1) - x1, (h - 1) - y1, (w - 1) - x2, (h - 1) - y2, col);
                // Connecting cross struts every 8 nodes
                if (i % 8 == 0) {
                    draw_line(x1, y1, (w - 1) - x1, (h - 1) - y1, static_cast <std::uint8_t>(col / 2));
                }
            }
        }
    }
}

void linedance_effect::draw() {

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
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <linedance_effect>();
    }}};
} // namespace

} // namespace demoscene
