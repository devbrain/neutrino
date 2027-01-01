#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Electric field lines: lines traced step by step along the field of moving point
 *        charges, over bands of their potential.
 *
 * Four charges move on Lissajous paths, two positive and two negative, each negative one the
 * mirror of a positive one through the centre. The field at a point is E = Σ 1000·q·d/r³, d the
 * way from a charge to the point and r² = |d|² + 4, which keeps it finite at the charge. From
 * each positive charge 16 lines start 7 pixels out, evenly round it; each plots a pixel and steps
 * 1.5 pixels along E/|E|, up to 140 times, its colour running from entry 201 to 239 as it goes,
 * and ends where it leaves the screen or enters a negative charge. In the heatmap mode each 2 by
 * 2 block behind them takes the colour of the potential V = Σ 120·q/r at its top left pixel: from
 * entry 101 up where V is above 0, from 1 where it is below, by |V|·3 + 15·sin 1.5V, so the sine
 * lays bands along the equipotentials over the rise towards each charge. The grid mode draws a
 * dotted grid with axes instead, the third mode the lines alone; the charges are discs drawn
 * over it all.
 *
 * After: the gallery's own, after the idea of FIELD.PAS (Bas van Gaalen); not a translation.
 * M changes the mode, C the colours, R starts again.
 */
class field_lines_effect final : public canvas_effect {
public:
    field_lines_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct charge {
        euler::vec2 <float> pos;
        float q; // +1 or -1
        float radius = 6.0f;
    };

    void init_palette();
    void reset_charges();
    /// The field at @p p: each charge's pull along the way from it, softened near it.
    [[nodiscard]] euler::vec2 <float> field_at(euler::vec2 <float> p) const noexcept;
    void trace_line(euler::vec2 <float> start, float sign);

    void render_heatmap();
    void render_dot_grid();
    void render_field_lines();
    void render_charges();

    std::vector <charge> m_charges;
    std::array <float, 1024> m_sine_table{};

    int m_display_mode = 0; // 0: heatmap and lines, 1: grid and lines, 2: lines alone
    int m_color_theme = 0;
};

// The two themes, each a gradient from entry 0, which then becomes the background.
// Cyan and amber:
// 1..100: negative potential, dark blue to cyan
// 101..200: positive potential, brown to amber
// 201..240: the lines, green to white
// 241..255: white, the charges' centres
constexpr neutrino::palette_stop cyan_amber[] = {
    {0, {0, 40, 80}}, {100, {40, 180, 255}}, {101, {100, 30, 0}}, {200, {255, 170, 30}},
    {201, {80, 255, 120}}, {240, {255, 255, 255}}, {255, {255, 255, 255}}};
// Violet and magenta: the same bands, with gold lines
constexpr neutrino::palette_stop violet_magenta[] = {
    {0, {60, 0, 100}}, {100, {180, 30, 255}}, {101, {180, 20, 120}}, {200, {255, 80, 220}},
    {201, {255, 240, 100}}, {240, {255, 240, 100}}, {241, {255, 255, 255}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 2> themes{cyan_amber, violet_magenta};

// The charges' paths: the second and the fourth mirror the first and the third through the centre
constexpr std::array <orbit_params, 4> charge_paths{{
    {.x = {.centre = 160.0f, .amplitude = 70.0f, .rate = 0.9f, .shape = wave::cosine},
     .y = {.centre = 100.0f, .amplitude = 45.0f, .rate = 0.9f}},
    {.x = {.centre = 160.0f, .amplitude = -70.0f, .rate = 0.9f, .shape = wave::cosine},
     .y = {.centre = 100.0f, .amplitude = -45.0f, .rate = 0.9f}},
    {.x = {.centre = 160.0f, .amplitude = 50.0f, .rate = 1.4f},
     .y = {.centre = 100.0f, .amplitude = 40.0f, .rate = 1.1f, .shape = wave::cosine}},
    {.x = {.centre = 160.0f, .amplitude = -50.0f, .rate = 1.4f},
     .y = {.centre = 100.0f, .amplitude = -40.0f, .rate = 1.1f, .shape = wave::cosine}},
}};

} // namespace

field_lines_effect::field_lines_effect() {
    // A sine table of 1024 steps a turn, for the potential's bands
    constexpr float two_pi = euler::constants <float>::two_pi;
    for (std::size_t i = 0; i < m_sine_table.size(); ++i) {
        const float angle = static_cast <float>(i) * (two_pi / static_cast <float>(m_sine_table.size()));
        m_sine_table[i] = euler::sin(angle);
    }

    reset();
}

void field_lines_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(8, 10, 18)); // the background
}

void field_lines_effect::reset_charges() {
    m_charges.clear();
    // Two positive charges and two negative, each negative one across the centre from a positive one
    m_charges.push_back({euler::vec2 <float>{100.0f,  70.0f}, +1.0f, 6.0f});
    m_charges.push_back({euler::vec2 <float>{220.0f, 130.0f}, -1.0f, 6.0f});
    m_charges.push_back({euler::vec2 <float>{220.0f,  70.0f}, +1.0f, 6.0f});
    m_charges.push_back({euler::vec2 <float>{100.0f, 130.0f}, -1.0f, 6.0f});
}

void field_lines_effect::reset() {
    m_color_theme = 0;
    init_palette();
    reset_charges();
    reset_time();
    m_display_mode = 0;
}

euler::vec2 <float> field_lines_effect::field_at(euler::vec2 <float> p) const noexcept {
    euler::vec2 <float> field{0.0f, 0.0f};

    for (const auto& c : m_charges) {
        const euler::vec2 <float> d = p - c.pos;
        const float r2 = euler::length_squared(d) + 4.0f; // + 4 keeps the field finite at the charge
        const float inv_r = euler::rcp(euler::sqrt(r2));
        const float scale = c.q * 1000.0f * (inv_r / r2);

        field += d * scale;
    }
    return field;
}

void field_lines_effect::trace_line(euler::vec2 <float> start, float sign) {
    constexpr int max_steps = 140;
    constexpr float step_size = 1.5f;

    euler::vec2 <float> cur = start;

    // A line ends inside a negative charge, a sink
    const auto in_sink = [this](euler::vec2 <float> p) {
        for (const auto& c : m_charges) {
            if (c.q < 0.0f && euler::distance_squared(p, c.pos) < c.radius * c.radius) {
                return true;
            }
        }
        return false;
    };

    WITH_PIXELS(canvas(), px) {
        for (int step = 0; step < max_steps; ++step) {
            const int ix = static_cast <int>(euler::floor(cur.x()));
            const int iy = static_cast <int>(euler::floor(cur.y()));

            if (static_cast <unsigned>(ix) >= screen_width ||
                static_cast <unsigned>(iy) >= screen_height) break;

            if (in_sink(cur)) break;

            const std::uint8_t line_color = static_cast <std::uint8_t>(201 + (step * 39 / max_steps));
            px.row(iy)[static_cast <std::size_t>(ix)] = line_color;

            // A step of step_size along the field, or against it for a negative sign
            const euler::vec2 <float> field = field_at(cur);
            const float len2 = euler::length_squared(field);
            if (len2 < 1e-6f) break;

            const float inv_len = euler::rcp(euler::sqrt(len2)) * (sign * step_size);
            cur += field * inv_len;
        }
    }
}

void field_lines_effect::render_heatmap() {
    auto pixels = canvas().lock(); // until the heatmap is drawn
    constexpr float rad_to_lut = 1024.0f / euler::constants <float>::two_pi;

    const float cx0 = m_charges[0].pos.x(), cy0 = m_charges[0].pos.y(), q0_scaled = m_charges[0].q * 120.0f;
    const float cx1 = m_charges[1].pos.x(), cy1 = m_charges[1].pos.y(), q1_scaled = m_charges[1].q * 120.0f;
    const float cx2 = m_charges[2].pos.x(), cy2 = m_charges[2].pos.y(), q2_scaled = m_charges[2].q * 120.0f;
    const float cx3 = m_charges[3].pos.x(), cy3 = m_charges[3].pos.y(), q3_scaled = m_charges[3].q * 120.0f;

    // A potential's colour: banded by the sine table, 101.. for positive, 1.. for negative
    const auto potential_color = [this](float potential) {
        const int lut_idx = static_cast <int>(potential * (1.5f * rad_to_lut)) & 1023;
        const float band = m_sine_table[lut_idx];
        const int base = potential > 0.0f ? 101 : 1;
        const int level = static_cast <int>((euler::abs(potential) * 3.0f) + band * 15.0f);
        return static_cast <std::uint8_t>(base + euler::clamp(level, 0, 98));
    };

    // The potential at each 2x2 block's top left pixel
    shade_blocks(pixels, neutrino::dim{2, 2}, [&](int x, int y) {
        const float fy = static_cast <float>(y);
        const float dy0_sq = (fy - cy0) * (fy - cy0) + 4.0f;
        const float dy1_sq = (fy - cy1) * (fy - cy1) + 4.0f;
        const float dy2_sq = (fy - cy2) * (fy - cy2) + 4.0f;
        const float dy3_sq = (fy - cy3) * (fy - cy3) + 4.0f;

        const float fx = static_cast <float>(x);
        const float dx0 = fx - cx0;
        const float dx1 = fx - cx1;
        const float dx2 = fx - cx2;
        const float dx3 = fx - cx3;

        const float inv_r0 = 1.0f / euler::sqrt(dx0 * dx0 + dy0_sq);
        const float inv_r1 = 1.0f / euler::sqrt(dx1 * dx1 + dy1_sq);
        const float inv_r2 = 1.0f / euler::sqrt(dx2 * dx2 + dy2_sq);
        const float inv_r3 = 1.0f / euler::sqrt(dx3 * dx3 + dy3_sq);

        const float potential = (q0_scaled * inv_r0 + q1_scaled * inv_r1)
                                + (q2_scaled * inv_r2 + q3_scaled * inv_r3);
        return potential_color(potential);
    });
}

void field_lines_effect::render_dot_grid() {
    // Dots 10 pixels apart, with axes through the centre
    constexpr int step = 10;
    constexpr int mid_x = 160;
    constexpr int mid_y = 100;
    constexpr std::uint8_t grid_col = 25;

    // Dots at grid intersections
    for (int y = mid_y - 8 * step; y <= mid_y + 8 * step; y += step) {
        for (int x = mid_x - 14 * step; x <= mid_x + 14 * step; x += step) {
            canvas().draw_point(x, y, grid_col);
        }
    }

    // Center axes
    canvas().draw_line(mid_x - 14 * step, mid_y, mid_x + 14 * step, mid_y, 45);
    canvas().draw_line(mid_x, mid_y - 8 * step, mid_x, mid_y + 8 * step, 45);

    // Tick marks every 10 pixels
    for (int x = mid_x - 14 * step; x <= mid_x + 14 * step; x += step) {
        canvas().draw_point(x, mid_y - 1, 60);
        canvas().draw_point(x, mid_y + 1, 60);
    }
    for (int y = mid_y - 8 * step; y <= mid_y + 8 * step; y += step) {
        canvas().draw_point(mid_x - 1, y, 60);
        canvas().draw_point(mid_x + 1, y, 60);
    }
}

void field_lines_effect::render_field_lines() {
    constexpr int rays_per_charge = 16;
    for (const auto& c : m_charges) {
        if (c.q > 0.0f) {
            for (int i = 0; i < rays_per_charge; ++i) {
                const float angle = static_cast <float>(i) * (euler::constants <float>::two_pi
                                                             / static_cast <float>(rays_per_charge));
                // From just outside the charge's rim
                const auto [sin_a, cos_a] = euler::sincos(angle);
                trace_line(c.pos + euler::vec2 <float>{cos_a, sin_a} * (c.radius + 1.0f), +1.0f);
            }
        }
    }
}

void field_lines_effect::render_charges() {
    for (const auto& c : m_charges) {
        const int cx = static_cast <int>(c.pos.x());
        const int cy = static_cast <int>(c.pos.y());
        const int ir = static_cast <int>(c.radius);

        const std::uint8_t core_col = (c.q > 0.0f) ? 190 : 80;

        canvas().draw_circle_fill(cx, cy, ir, core_col);
        // the centre white
        canvas().draw_point(cx, cy, 255);
    }
}

void field_lines_effect::step(float, const neutrino::input_snapshot& in) {
    for (std::size_t i = 0; i < charge_paths.size(); ++i) {
        m_charges[i].pos = orbit(time(), charge_paths[i]).vec();
    }

    if (in.pressed(neutrino::key::m)) {
        m_display_mode = cycle(m_display_mode, 3);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void field_lines_effect::draw() {
    canvas().clear(0);

    // The heatmap or the grid behind the lines
    if (m_display_mode == 0) {
        render_heatmap();
    } else if (m_display_mode == 1) {
        render_dot_grid();
    }

    render_field_lines();
    render_charges();
}

namespace {
const registration card{{
    .number = 18,
    .name = "Electric Field Lines",
    .summary = "Field lines and contours of charges",
    .original_file = "the gallery's own, after FIELD.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "E(r) = Σ q_i · (r - r_i) / |r - r_i|³; r_{k+1} = r_k + Δs · E / |E|",
    .description = "Field lines traced from two moving positive charges towards two negative ones, over bands "
                   "of their potential or a grid.",
    .controls_hint = "M: Mode (Heatmap / Dot Grid / Lines Only) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <field_lines_effect>();
    }}};
} // namespace

} // namespace demoscene
