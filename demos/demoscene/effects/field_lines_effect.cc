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

#if defined(__x86_64__) || defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's Electric Field Lines (FIELD.PAS).
 *
 * Demonstrates:
 * - Coulomb's Law vector field integration: E(r) = Σ qi · (r - ri) / |r - ri|³.
 * - Field line numerical integration using normalized Euler steps.
 * - Real-time SIMD-accelerated equipotential scalar potential field coloring.
 * - Positive and negative point charges moving on Lissajous orbits.
 * - Authentic 1994 FIELD.PAS coordinate grid mode.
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
        float q; // Positive (+1) or Negative (-1)
        float radius = 6.0f;
    };

    void init_palette();
    void reset_charges();
    /// The field at @p p: each charge's pull along the way from it, softened near it.
    [[nodiscard]] euler::vec2 <float> field_at(euler::vec2 <float> p) const noexcept;
    void trace_line(euler::vec2 <float> start, float sign);

    void render_heatmap();
    void render_retro_grid();
    void render_field_lines();
    void render_charges();

    std::vector <charge> m_charges;
    std::array <float, 1024> m_sin_lut{};

    int m_display_mode = 0; // 0 = Heatmap + Lines, 1 = Retro Grid + Lines (FIELD.PAS), 2 = Lines Only
    int m_color_theme = 0;
};

// The two themes, each a gradient from entry 0, which then becomes the background.
// Electrostatic Cyan & Amber:
// 1..100: Negative potential (Blue / Cyan)
// 101..200: Positive potential (Red / Amber Gold)
// 201..240: Electric Field Lines (Blinding Neon Green/White)
// 241..255: White (the charges' center sparks)
constexpr neutrino::palette_stop cyan_amber[] = {
    {0, {0, 40, 80}}, {100, {40, 180, 255}}, {101, {100, 30, 0}}, {200, {255, 170, 30}},
    {201, {80, 255, 120}}, {240, {255, 255, 255}}, {255, {255, 255, 255}}};
// Deep Space Violet & Neon Magenta: the same bands, with gold lines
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
    // Precompute 1024-entry sine LUT for fast potential contour calculation
    constexpr float two_pi = euler::constants <float>::two_pi;
    for (std::size_t i = 0; i < m_sin_lut.size(); ++i) {
        const float angle = static_cast <float>(i) * (two_pi / static_cast <float>(m_sin_lut.size()));
        m_sin_lut[i] = euler::sin(angle);
    }

    reset();
}

void field_lines_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(8, 10, 18)); // Dark laboratory background
}

void field_lines_effect::reset_charges() {
    m_charges.clear();
    // 4 dynamic point charges: 2 positive, 2 negative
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
        const float r2 = euler::length_squared(d) + 4.0f; // Softening epsilon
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
        const float band = m_sin_lut[lut_idx];
        const int base = potential > 0.0f ? 101 : 1;
        const int level = static_cast <int>((euler::abs(potential) * 3.0f) + band * 15.0f);
        return static_cast <std::uint8_t>(base + euler::clamp(level, 0, 98));
    };

#if defined(__x86_64__) || defined(_M_X64) || defined(__SSE2__)
    const __m128 v_cx0 = _mm_set1_ps(cx0), v_cy0 = _mm_set1_ps(cy0), v_q0 = _mm_set1_ps(q0_scaled);
    const __m128 v_cx1 = _mm_set1_ps(cx1), v_cy1 = _mm_set1_ps(cy1), v_q1 = _mm_set1_ps(q1_scaled);
    const __m128 v_cx2 = _mm_set1_ps(cx2), v_cy2 = _mm_set1_ps(cy2), v_q2 = _mm_set1_ps(q2_scaled);
    const __m128 v_cx3 = _mm_set1_ps(cx3), v_cy3 = _mm_set1_ps(cy3), v_q3 = _mm_set1_ps(q3_scaled);

    const __m128 x_offsets = _mm_set_ps(6.0f, 4.0f, 2.0f, 0.0f);
    const __m128 eps = _mm_set1_ps(4.0f);

    for (int y = 0; y < screen_height; y += 2) {
        const __m128 fy = _mm_set1_ps(static_cast <float>(y));
        const __m128 dy0 = _mm_sub_ps(fy, v_cy0);
        const __m128 dy1 = _mm_sub_ps(fy, v_cy1);
        const __m128 dy2 = _mm_sub_ps(fy, v_cy2);
        const __m128 dy3 = _mm_sub_ps(fy, v_cy3);

        const __m128 dy0_sq = _mm_add_ps(_mm_mul_ps(dy0, dy0), eps);
        const __m128 dy1_sq = _mm_add_ps(_mm_mul_ps(dy1, dy1), eps);
        const __m128 dy2_sq = _mm_add_ps(_mm_mul_ps(dy2, dy2), eps);
        const __m128 dy3_sq = _mm_add_ps(_mm_mul_ps(dy3, dy3), eps);

        std::uint8_t* row0 = pixels.row(y).data();
        std::uint8_t* row1 = pixels.row(y + 1).data();

        for (int x = 0; x < screen_width; x += 8) {
            const __m128 fx = _mm_add_ps(_mm_set1_ps(static_cast <float>(x)), x_offsets);

            const __m128 dx0 = _mm_sub_ps(fx, v_cx0);
            const __m128 dx1 = _mm_sub_ps(fx, v_cx1);
            const __m128 dx2 = _mm_sub_ps(fx, v_cx2);
            const __m128 dx3 = _mm_sub_ps(fx, v_cx3);

            const __m128 r0_sq = _mm_add_ps(_mm_mul_ps(dx0, dx0), dy0_sq);
            const __m128 r1_sq = _mm_add_ps(_mm_mul_ps(dx1, dx1), dy1_sq);
            const __m128 r2_sq = _mm_add_ps(_mm_mul_ps(dx2, dx2), dy2_sq);
            const __m128 r3_sq = _mm_add_ps(_mm_mul_ps(dx3, dx3), dy3_sq);

            // 1/√ correctly rounded, as the scalar path computes it, so the frames are the same
            const __m128 one = _mm_set1_ps(1.0f);
            const __m128 inv_r0 = _mm_div_ps(one, _mm_sqrt_ps(r0_sq));
            const __m128 inv_r1 = _mm_div_ps(one, _mm_sqrt_ps(r1_sq));
            const __m128 inv_r2 = _mm_div_ps(one, _mm_sqrt_ps(r2_sq));
            const __m128 inv_r3 = _mm_div_ps(one, _mm_sqrt_ps(r3_sq));

            const __m128 pot = _mm_add_ps(
                _mm_add_ps(_mm_mul_ps(v_q0, inv_r0), _mm_mul_ps(v_q1, inv_r1)),
                _mm_add_ps(_mm_mul_ps(v_q2, inv_r2), _mm_mul_ps(v_q3, inv_r3))
            );

            alignas(16) float p[4];
            _mm_store_ps(p, pot);

            for (int k = 0; k < 4; ++k) {
                const std::uint8_t col = potential_color(p[k]);
                const int px = x + k * 2;
                row0[px] = row0[px + 1] = col;
                row1[px] = row1[px + 1] = col;
            }
        }
    }
#else
    // Portable scalar fallback, the potential at each 2x2 block's top left pixel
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

        // Summed in the SSE path's order
        const float potential = (q0_scaled * inv_r0 + q1_scaled * inv_r1)
                                + (q2_scaled * inv_r2 + q3_scaled * inv_r3);
        return potential_color(potential);
    });
#endif
}

void field_lines_effect::render_retro_grid() {
    // Authentic 1994 FIELD.PAS coordinate grid
    constexpr int step = 10;
    constexpr int mid_x = 160;
    constexpr int mid_y = 100;
    constexpr std::uint8_t grid_col = 25; // Subtle laboratory grid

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
        // White center spark
        canvas().draw_point(cx, cy, 255);
    }
}

void field_lines_effect::step(float, const neutrino::input_snapshot& in) {
    // Orbit charges continuously
    for (std::size_t i = 0; i < charge_paths.size(); ++i) {
        m_charges[i].pos = orbit(time(), charge_paths[i]).vec();
    }

    // Toggle display modes: 0 = Heatmap + Lines, 1 = Retro Grid + Lines, 2 = Lines Only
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

    // 1. Background layer (Heatmap or Retro Grid)
    if (m_display_mode == 0) {
        render_heatmap();
    } else if (m_display_mode == 1) {
        render_retro_grid();
    }

    // 2. Electric Force Field Lines
    render_field_lines();

    // 3. Point Charges
    render_charges();
}

namespace {
const registration card{{
    .number = 18,
    .name = "Electric Field Lines",
    .summary = "Field lines and contours of charges",
    .original_file = "FIELD.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "E(r) = Σ q_i · (r - r_i) / |r - r_i|³; r_{k+1} = r_k + Δs · E / |E|",
    .description = "High-performance electrostatic field line simulation with SIMD equipotential contours and retro "
                   "grid.",
    .controls_hint = "M: Mode (Heatmap / Retro Grid / Lines Only) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <field_lines_effect>();
    }}};
} // namespace

} // namespace demoscene
