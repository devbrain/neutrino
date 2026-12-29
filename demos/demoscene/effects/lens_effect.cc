#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <vector>
#include <euler/angles/radian.hh>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port: a reconstruction of Bas van Gaalen's Spherical Refraction Lens (LENS.PAS).
 *
 * Demonstrates:
 * - 2.5D optical refraction simulation via hemispherical displacement fields.
 * - Displacement calculation: z = √(R² - x² - y²); offset = 0.45 · (R - z).
 * - Interactive lens positioning and automated harmonic bouncing.
 */
class lens_effect final : public effect_base {
public:
    lens_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void precompute_lens();
    void build_background();

    static constexpr int radius = 32;
    static constexpr int diameter = radius * 2;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::vector<int8_t> m_displacement_map; // diameter x diameter (Δx, Δy) pairs
    std::vector<uint8_t> m_background;      // (320 x 200)

    float m_lens_x = 160.0f;
    float m_lens_y = 100.0f;
    euler::radian<float> m_bounce_phase_x{0.0f};
    euler::radian<float> m_bounce_phase_y{1.5f};
    bool m_auto_bounce = true;
};

} // namespace

lens_effect::lens_effect()
    : m_displacement_map(diameter * diameter * 2, 0)
    , m_background(screen_pixel_count, 0)
{
    reset();
}

void lens_effect::precompute_lens() {
    // Calculate hemispherical displacement vector field (Δx, Δy)
    constexpr float r_sq = static_cast<float>(radius * radius);

    for (int dy = -radius; dy < radius; ++dy) {
        for (int dx = -radius; dx < radius; ++dx) {
            const float dist_sq = static_cast<float>(dx * dx + dy * dy);
            const size_t idx = static_cast<size_t>((dy + radius) * diameter + (dx + radius)) * 2;

            if (dist_sq < r_sq) {
                const float z = std::sqrt(r_sq - dist_sq);
                // Displacement vector pointing outward/magnifying
                const float factor = (static_cast<float>(radius) - z) * 0.45f;
                const float dist = std::sqrt(dist_sq);

                if (dist > 1e-3f) {
                    const int8_t disp_x = static_cast<int8_t>((static_cast<float>(dx) / dist) * factor);
                    const int8_t disp_y = static_cast<int8_t>((static_cast<float>(dy) / dist) * factor);
                    m_displacement_map[idx + 0] = disp_x;
                    m_displacement_map[idx + 1] = disp_y;
                }
            } else {
                m_displacement_map[idx + 0] = 0;
                m_displacement_map[idx + 1] = 0;
            }
        }
    }
}

void lens_effect::build_background() {
    // Generate a vibrant retro checkerboard backdrop with embedded geometric rings
    for (int y = 0; y < screen_height; ++y) {
        for (int x = 0; x < screen_width; ++x) {
            const int check = ((x / 20) + (y / 20)) % 2;
            const float dx = static_cast<float>(x - 160);
            const float dy = static_cast<float>(y - 100);
            const float dist = std::sqrt(dx * dx + dy * dy);

            uint8_t color_idx = check ? 20 : 10;

            // Concentric target rings across backdrop
            if (static_cast<int>(dist) % 30 < 4) {
                color_idx = 45; // Golden rings
            }

            m_background[static_cast<size_t>(y * screen_width + x)] = color_idx;
        }
    }
}

void lens_effect::reset() {
    precompute_lens();
    build_background();

    // Setup palette:
    // 0 = black
    // 10 = deep navy / slate blue
    // 20 = warm rust orange
    // 45 = bright gold
    // 50..60 = lens metallic rim
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0));
    m_canvas.set_palette_color(10, neutrino::color(25, 35, 65));
    m_canvas.set_palette_color(20, neutrino::color(180, 70, 40));
    m_canvas.set_palette_color(45, neutrino::color(255, 200, 50));

    // Lens golden brass rim
    for (int i = 50; i <= 60; ++i) {
        const float t = static_cast<float>(i - 50) / 10.0f;
        m_canvas.set_palette_color(static_cast<uint8_t>(i),
                                   neutrino::color(static_cast<uint8_t>(180 + t * 75),
                                                   static_cast<uint8_t>(140 + t * 90),
                                                   static_cast<uint8_t>(40 + t * 100)));
    }
}

void lens_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    // Interactive controls
    if (in.pressed(neutrino::key::space)) {
        m_auto_bounce = !m_auto_bounce;
    }

    if (in.held(neutrino::key::left))  { m_lens_x -= 120.0f * dt_sec; m_auto_bounce = false; }
    if (in.held(neutrino::key::right)) { m_lens_x += 120.0f * dt_sec; m_auto_bounce = false; }
    if (in.held(neutrino::key::up))    { m_lens_y -= 120.0f * dt_sec; m_auto_bounce = false; }
    if (in.held(neutrino::key::down))  { m_lens_y += 120.0f * dt_sec; m_auto_bounce = false; }

    if (in.pressed(neutrino::key::r)) {
        m_lens_x = 160.0f;
        m_lens_y = 100.0f;
        m_auto_bounce = true;
    }

    if (m_auto_bounce) {
        m_bounce_phase_x += euler::radian<float>(1.5f * dt_sec);
        m_bounce_phase_y += euler::radian<float>(2.1f * dt_sec);

        m_lens_x = 160.0f + 110.0f * std::cos(m_bounce_phase_x.value());
        m_lens_y = 100.0f + 55.0f * std::sin(m_bounce_phase_y.value());
    }

    m_lens_x = std::clamp(m_lens_x, static_cast<float>(radius), static_cast<float>(screen_width - radius));
    m_lens_y = std::clamp(m_lens_y, static_cast<float>(radius), static_cast<float>(screen_height - radius));
}

void lens_effect::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, pixels) {
        // 1. Copy unmodified background to canvas
        for (int y = 0; y < screen_height; ++y) {
            const uint8_t* src = m_background.data() + static_cast<size_t>(y) * screen_width;
            std::memcpy(pixels.row(y).data(), src, screen_width);
        }

        const int origin_x = static_cast<int>(m_lens_x) - radius;
        const int origin_y = static_cast<int>(m_lens_y) - radius;

        // 2. Refract pixels within the lens bounds
        constexpr int r_sq = radius * radius;

        for (int dy = 0; dy < diameter; ++dy) {
            const int py = origin_y + dy;
            if (py < 0 || py >= screen_height) continue;
            const auto row = pixels.row(py);

            for (int dx = 0; dx < diameter; ++dx) {
                const int px = origin_x + dx;
                if (px < 0 || px >= screen_width) continue;

                const int rel_x = dx - radius;
                const int rel_y = dy - radius;
                const int dist_sq = rel_x * rel_x + rel_y * rel_y;

                if (dist_sq < r_sq) {
                    const size_t disp_idx = static_cast<size_t>(dy * diameter + dx) * 2;
                    const int sample_x = std::clamp(px - m_displacement_map[disp_idx + 0], 0, screen_width - 1);
                    const int sample_y = std::clamp(py - m_displacement_map[disp_idx + 1], 0, screen_height - 1);

                    const auto sample = static_cast<size_t>(sample_y * screen_width + sample_x);
                    row[static_cast<size_t>(px)] = m_background[sample];
                } else if (dist_sq <= r_sq + (radius * 2)) {
                    // Glass bezel rim
                    row[static_cast<size_t>(px)] = 55;
                }
            }
        }
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 7,
    .name = "Spherical Refraction Lens",
    .original_file = "LENS.PAS (1994)",
    .author = "Bas van Gaalen",
    .math_formula = "z = √(R² - x² - y²); Δp = (R - z)/2; P_screen(p) = P_bg(p + Δp)",
    .description = "Hemispherical optical distortion map refracting and magnifying the background scene in real time.",
    .controls_hint = "Arrows: Steer Lens | Space: Toggle Auto-Bounce | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<lens_effect>();
    }}};
} // namespace

} // namespace demoscene
