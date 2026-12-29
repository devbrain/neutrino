#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <array>
#include <vector>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>
#include <algorithm>
#include <cmath>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Asynchronous Twinkling & Blinking Stars with Diffraction Flare Bitmasks.
 *
 * Origin: the gallery's own, not a port, after STARS2.PAS by Bas van Gaalen (1995).
 *
 * Demonstrates:
 * - Asynchronous stellar twinkling with 20-phase luminance envelopes.
 * - Dual 5x5 diffraction spike flare bitmasks (compact cross -> extended stellar flare).
 * - Multi-band DAC palette organization (6 spectral color groups: Red, Green, Blue, Yellow, Cyan, White).
 * - Constellation line graph synthesis between neighboring stellar peaks.
 * - Real-time meteor / shooting star streaks.
 */
class blinking_stars_effect final : public effect_base {
public:
    blinking_stars_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void reset_stars();
    void spawn_meteor();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    struct star {
        int x;
        int y;
        int phase;
        int color_group;
        int duration;
        bool active;
    };

    struct meteor {
        float x;
        float y;
        float vx;
        float vy;
        float life;
        bool active;
    };

    static constexpr size_t max_stars = 300;
    std::vector<star> m_stars;
    size_t m_star_count = 120;

    std::vector<meteor> m_meteors;

    int m_sky_mode = 0;      // 0 = Authentic 1995 Stars, 1 = Constellation Graph
    int m_theme = 0;         // 0 = Authentic Spectral Rainbow, 1 = Diamond White, 2 = Cyberpunk Neon
    float m_meteor_timer = 0.0f;

    neutrino::random_generator m_rng{1995};
};

} // namespace

namespace {

// Authentic 5x5 diffraction spike flare bitmasks from STARS2.PAS
constexpr std::array<std::array<std::array<uint8_t, 5>, 5>, 2> k_bitmasks = {{
    {{
        {0, 0, 1, 0, 0},
        {0, 0, 3, 0, 0},
        {1, 3, 6, 3, 1},
        {0, 0, 3, 0, 0},
        {0, 0, 1, 0, 0}
    }},
    {{
        {0, 0, 6, 0, 0},
        {0, 0, 3, 0, 0},
        {6, 3, 1, 3, 6},
        {0, 0, 3, 0, 0},
        {0, 0, 6, 0, 0}
    }}
}};

} // namespace

blinking_stars_effect::blinking_stars_effect() {
    reset();
}

void blinking_stars_effect::reset() {
    m_canvas.clear(0);
    init_palette();
    reset_stars();
    m_meteors.clear();
}

void blinking_stars_effect::init_palette() {
    m_canvas.set_palette_color(0, neutrino::from_vga6(0, 0, 0)); // Void black

    constexpr uint8_t f = 6; // Intensity factor from STARS2.PAS

    if (m_theme == 0) { // Authentic 1995 STARS2.PAS Spectral Rainbow
        for (int i = 1; i <= 10; ++i) {
            const uint8_t c = static_cast<uint8_t>(f * i);

            // Red group (1..30)
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::from_vga6(c, 0, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(21 - i), neutrino::from_vga6(c, 0, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(20 + i), neutrino::from_vga6(0, 0, 0));

            // Green group (31..60)
            m_canvas.set_palette_color(static_cast<uint8_t>(30 + i), neutrino::from_vga6(0, c, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(51 - i), neutrino::from_vga6(0, c, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(50 + i), neutrino::from_vga6(0, 0, 0));

            // Blue group (61..90)
            m_canvas.set_palette_color(static_cast<uint8_t>(60 + i), neutrino::from_vga6(0, 0, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(81 - i), neutrino::from_vga6(0, 0, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(80 + i), neutrino::from_vga6(0, 0, 0));

            // Yellow group (91..120)
            m_canvas.set_palette_color(static_cast<uint8_t>(90 + i), neutrino::from_vga6(c, c, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(111 - i), neutrino::from_vga6(c, c, 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(110 + i), neutrino::from_vga6(0, 0, 0));

            // Cyan group (121..150)
            m_canvas.set_palette_color(static_cast<uint8_t>(120 + i), neutrino::from_vga6(0, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(141 - i), neutrino::from_vga6(0, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(140 + i), neutrino::from_vga6(0, 0, 0));

            // White group (151..180)
            m_canvas.set_palette_color(static_cast<uint8_t>(150 + i), neutrino::from_vga6(c, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(171 - i), neutrino::from_vga6(c, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(170 + i), neutrino::from_vga6(0, 0, 0));
        }
    } else if (m_theme == 1) { // Diamond White & Sirius Blue
        for (int i = 1; i <= 10; ++i) {
            const uint8_t c = static_cast<uint8_t>(f * i);
            const uint8_t b = static_cast<uint8_t>(std::min(63, c + 3));

            for (int g = 0; g < 6; ++g) {
                const int base = g * 30;
                m_canvas.set_palette_color(static_cast<uint8_t>(base + i), neutrino::from_vga6(c, c, b));
                m_canvas.set_palette_color(static_cast<uint8_t>(base + 21 - i), neutrino::from_vga6(c, c, b));
                m_canvas.set_palette_color(static_cast<uint8_t>(base + 20 + i), neutrino::from_vga6(0, 0, 0));
            }
        }
    } else { // Cyberpunk Neon
        for (int i = 1; i <= 10; ++i) {
            const uint8_t c = static_cast<uint8_t>(f * i);

            // Hot Pink
            m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::from_vga6(c, 0, static_cast<uint8_t>(c / 2)));
            m_canvas.set_palette_color(static_cast<uint8_t>(21 - i),
                                       neutrino::from_vga6(c, 0, static_cast<uint8_t>(c / 2)));

            // Laser Aqua
            m_canvas.set_palette_color(static_cast<uint8_t>(30 + i), neutrino::from_vga6(0, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(51 - i), neutrino::from_vga6(0, c, c));

            // Electric Violet
            m_canvas.set_palette_color(static_cast<uint8_t>(60 + i),
                                       neutrino::from_vga6(static_cast<uint8_t>(c / 2), 0, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(81 - i),
                                       neutrino::from_vga6(static_cast<uint8_t>(c / 2), 0, c));

            // Amber Gold
            m_canvas.set_palette_color(static_cast<uint8_t>(90 + i),
                                       neutrino::from_vga6(c, static_cast<uint8_t>(c * 3 / 4), 0));
            m_canvas.set_palette_color(static_cast<uint8_t>(111 - i),
                                       neutrino::from_vga6(c, static_cast<uint8_t>(c * 3 / 4), 0));

            // Neon Mint
            m_canvas.set_palette_color(static_cast<uint8_t>(120 + i),
                                       neutrino::from_vga6(0, c, static_cast<uint8_t>(c / 2)));
            m_canvas.set_palette_color(static_cast<uint8_t>(141 - i),
                                       neutrino::from_vga6(0, c, static_cast<uint8_t>(c / 2)));

            // Brilliant White
            m_canvas.set_palette_color(static_cast<uint8_t>(150 + i), neutrino::from_vga6(c, c, c));
            m_canvas.set_palette_color(static_cast<uint8_t>(171 - i), neutrino::from_vga6(c, c, c));
        }
    }

    // The constellation lines' colour (index 200)
    m_canvas.set_palette_color(200, neutrino::from_vga6(10, 15, 25));

    // Meteor trail colors (index 210..220)
    for (int i = 0; i <= 10; ++i) {
        const uint8_t c = static_cast<uint8_t>(i * 6);
        m_canvas.set_palette_color(static_cast<uint8_t>(210 + i),
                                   neutrino::from_vga6(c, c, static_cast<uint8_t>(std::min(63, c + 3))));
    }
}

void blinking_stars_effect::reset_stars() {
    m_stars.resize(max_stars);
    for (size_t i = 0; i < max_stars; ++i) {
        m_stars[i] = star{
            .x = 0,
            .y = 0,
            .phase = 0,
            .color_group = 0,
            .duration = m_rng.between(0, 30),
            .active = false
        };
    }
}

void blinking_stars_effect::spawn_meteor() {
    const float angle = 0.75f + m_rng.between(-0.2f, 0.2f);
    const float speed = m_rng.between(180.0f, 260.0f);

    m_meteors.push_back(meteor{
        .x = m_rng.between(50.0f, 270.0f),
        .y = m_rng.between(0.0f, 60.0f),
        .vx = -std::cos(angle) * speed,
        .vy = std::sin(angle) * speed,
        .life = 1.0f,
        .active = true
    });
}

void blinking_stars_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    if (in.pressed(neutrino::key::space)) {
        m_sky_mode = (m_sky_mode + 1) % 2;
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = (m_theme + 1) % 3;
        init_palette();
    }

    if (in.pressed(neutrino::key::s)) {
        spawn_meteor();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        m_star_count = std::min(max_stars, m_star_count + 20);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        m_star_count = std::max(size_t{40}, m_star_count - 20);
    }

    // Occasional natural shooting stars
    m_meteor_timer += dt_sec;
    if (m_meteor_timer > 4.5f) {
        spawn_meteor();
        m_meteor_timer = 0.0f;
    }

    // Update meteors
    for (auto& m : m_meteors) {
        if (!m.active) continue;
        m.x += m.vx * dt_sec;
        m.y += m.vy * dt_sec;
        m.life -= dt_sec * 1.6f;
        if (m.life <= 0.0f || m.x < 0.0f || m.y > 200.0f) {
            m.active = false;
        }
    }
    std::erase_if(m_meteors, [](const meteor& m) { return !m.active; });

    // Update stars (Authentic STARS2.PAS lifecycle)
    const size_t count = m_star_count;
    for (size_t i = 0; i < count; ++i) {
        auto& s = m_stars[i];
        if (!s.active) {
            s.duration--;
            if (s.duration < 0) {
                s.active = true;
                s.phase = 0;
                s.color_group = m_rng.between(0, 5) * 30;
                s.x = m_rng.between(2, 312);
                s.y = m_rng.between(2, 192);
            }
        } else {
            s.phase++;
            if (s.phase >= 20) {
                s.active = false;
                s.duration = m_rng.between(5, 35);
            }
        }
    }
}

void blinking_stars_effect::render(const neutrino::rect& viewport) {
    m_canvas.clear(0);

    // Mode 1: Constellation Lines between nearby bright twinkling stars
    if (m_sky_mode == 1) {
        constexpr int max_dist_sq = 45 * 45;
        const size_t count = m_star_count;

        for (size_t i = 0; i < count; ++i) {
            const auto& s1 = m_stars[i];
            if (!s1.active || s1.phase < 5 || s1.phase > 15) continue;

            for (size_t j = i + 1; j < count; ++j) {
                const auto& s2 = m_stars[j];
                if (!s2.active || s2.phase < 5 || s2.phase > 15) continue;

                const int dx = s2.x - s1.x;
                const int dy = s2.y - s1.y;
                const int dist_sq = dx * dx + dy * dy;

                if (dist_sq < max_dist_sq && dist_sq > 16) {
                    m_canvas.draw_line(s1.x + 2, s1.y + 2, s2.x + 2, s2.y + 2, 200);
                }
            }
        }
    }

    // Render active twinkling stars (Authentic bitmask stamp)
    const size_t count = m_star_count;
    WITH_PIXELS(m_canvas, px) {
        for (size_t i = 0; i < count; ++i) {
            const auto& s = m_stars[i];
            if (!s.active) continue;

            const size_t mask_idx = (s.phase > 10) ? 1 : 0;
            const auto& mask = k_bitmasks[mask_idx];

            for (int y = 0; y < 5; ++y) {
                const int dst_y = s.y + y;
                if (dst_y < 0 || dst_y >= screen_height) continue;
                const auto dst_row = px.row(dst_y);

                for (int x = 0; x < 5; ++x) {
                    const uint8_t mask_val = mask[y][x];
                    if (mask_val > 0) {
                        const int dst_x = s.x + x;
                        if (dst_x >= 0 && dst_x < screen_width) {
                            // STARS2.PAS formula: bitmask[phase > 10, x, y] + col + phase
                            const int col_idx = mask_val + s.color_group + s.phase;
                            dst_row[static_cast<size_t>(dst_x)] = static_cast<uint8_t>(col_idx & 0xFF);
                        }
                    }
                }
            }
        }
    }

    // Render shooting star streaks
    for (const auto& m : m_meteors) {
        if (!m.active) continue;
        const float dx = -m.vx * 0.08f;
        const float dy = -m.vy * 0.08f;

        const int x0 = static_cast<int>(m.x);
        const int y0 = static_cast<int>(m.y);
        const int x1 = static_cast<int>(m.x - dx);
        const int y1 = static_cast<int>(m.y - dy);

        m_canvas.draw_line(x0, y0, x1, y1, static_cast<uint8_t>(210 + static_cast<int>(m.life * 10.0f)));
        m_canvas.draw_point(x0, y0, 180); // White-hot meteor head
    }

    m_canvas.present(viewport);
}

namespace {
const registration card{{
    .number = 32,
    .name = "Blinking / Twinkling Stars",
    .original_file = "STARS2.PAS (Bas van Gaalen, 1995)",
    .author = "Bas van Gaalen",
    .math_formula = "L(t) = f(phase); bitmask[phase > 10, x, y]; P = bitmask + col + phase",
    .description = "Asynchronous twinkling stars with 20-phase luminance envelopes, dual 5x5 flare bitmasks, and "
                   "constellation graphs.",
    .controls_hint = "Space: Sky Mode | +/-: Star Count | S: Shooting Star | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<blinking_stars_effect>();
    }}};
} // namespace

} // namespace demoscene
