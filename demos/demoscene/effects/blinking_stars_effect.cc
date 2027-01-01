#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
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
class blinking_stars_effect final : public canvas_effect {
public:
    blinking_stars_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void reset_stars();
    void spawn_meteor();

    struct star {
        neutrino::point pos;
        int phase;
        int color_group;
        int duration;
        bool active;
    };

    struct meteor {
        euler::point2 <float> pos;
        euler::vec2 <float> velocity;  // pixels a second
        float life;
        bool active;
    };

    static constexpr std::size_t max_stars = 300;
    std::vector <star> m_stars;
    std::size_t m_star_count = 120;

    std::vector <meteor> m_meteors;

    int m_sky_mode = 0;      // 0 = Authentic 1995 Stars, 1 = Constellation Graph
    int m_theme = 0;         // 0 = Authentic Spectral Rainbow, 1 = Diamond White, 2 = Cyberpunk Neon
    float m_meteor_timer = 0.0f;

    neutrino::random_generator m_rng{1995};
};

} // namespace

namespace {

// Authentic 5x5 diffraction spike flare bitmasks from STARS2.PAS, row after row
constexpr std::array <std::array <std::uint8_t, 25>, 2> k_bitmasks = {{
    {
        0, 0, 1, 0, 0,
        0, 0, 3, 0, 0,
        1, 3, 6, 3, 1,
        0, 0, 3, 0, 0,
        0, 0, 1, 0, 0
    },
    {
        0, 0, 6, 0, 0,
        0, 0, 3, 0, 0,
        6, 3, 1, 3, 6,
        0, 0, 3, 0, 0,
        0, 0, 6, 0, 0
    }
}};

} // namespace

blinking_stars_effect::blinking_stars_effect() {
    reset();
}

void blinking_stars_effect::reset() {
    canvas().clear(0);
    init_palette();
    reset_stars();
    m_meteors.clear();
}

void blinking_stars_effect::init_palette() {
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0)); // Void black

    constexpr std::uint8_t f = 6; // Intensity factor from STARS2.PAS

    if (m_theme == 0) { // Authentic 1995 STARS2.PAS Spectral Rainbow
        for (int i = 1; i <= 10; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(f * i);

            // Red group (1..30)
            canvas().set_palette_color(static_cast <std::uint8_t>(i), neutrino::from_vga6(c, 0, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(21 - i), neutrino::from_vga6(c, 0, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(20 + i), neutrino::from_vga6(0, 0, 0));

            // Green group (31..60)
            canvas().set_palette_color(static_cast <std::uint8_t>(30 + i), neutrino::from_vga6(0, c, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(51 - i), neutrino::from_vga6(0, c, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(50 + i), neutrino::from_vga6(0, 0, 0));

            // Blue group (61..90)
            canvas().set_palette_color(static_cast <std::uint8_t>(60 + i), neutrino::from_vga6(0, 0, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(81 - i), neutrino::from_vga6(0, 0, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(80 + i), neutrino::from_vga6(0, 0, 0));

            // Yellow group (91..120)
            canvas().set_palette_color(static_cast <std::uint8_t>(90 + i), neutrino::from_vga6(c, c, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(111 - i), neutrino::from_vga6(c, c, 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(110 + i), neutrino::from_vga6(0, 0, 0));

            // Cyan group (121..150)
            canvas().set_palette_color(static_cast <std::uint8_t>(120 + i), neutrino::from_vga6(0, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(141 - i), neutrino::from_vga6(0, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(140 + i), neutrino::from_vga6(0, 0, 0));

            // White group (151..180)
            canvas().set_palette_color(static_cast <std::uint8_t>(150 + i), neutrino::from_vga6(c, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(171 - i), neutrino::from_vga6(c, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(170 + i), neutrino::from_vga6(0, 0, 0));
        }
    } else if (m_theme == 1) { // Diamond White & Sirius Blue
        for (int i = 1; i <= 10; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(f * i);
            const std::uint8_t b = static_cast <std::uint8_t>(euler::min(63, c + 3));

            for (int g = 0; g < 6; ++g) {
                const int base = g * 30;
                canvas().set_palette_color(static_cast <std::uint8_t>(base + i), neutrino::from_vga6(c, c, b));
                canvas().set_palette_color(static_cast <std::uint8_t>(base + 21 - i), neutrino::from_vga6(c, c, b));
                canvas().set_palette_color(static_cast <std::uint8_t>(base + 20 + i), neutrino::from_vga6(0, 0, 0));
            }
        }
    } else { // Cyberpunk Neon
        for (int i = 1; i <= 10; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(f * i);

            // Hot Pink
            canvas().set_palette_color(static_cast <std::uint8_t>(i),
                                       neutrino::from_vga6(c, 0, static_cast <std::uint8_t>(c / 2)));
            canvas().set_palette_color(static_cast <std::uint8_t>(21 - i),
                                       neutrino::from_vga6(c, 0, static_cast <std::uint8_t>(c / 2)));

            // Laser Aqua
            canvas().set_palette_color(static_cast <std::uint8_t>(30 + i), neutrino::from_vga6(0, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(51 - i), neutrino::from_vga6(0, c, c));

            // Electric Violet
            canvas().set_palette_color(static_cast <std::uint8_t>(60 + i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(c / 2), 0, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(81 - i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(c / 2), 0, c));

            // Amber Gold
            canvas().set_palette_color(static_cast <std::uint8_t>(90 + i),
                                       neutrino::from_vga6(c, static_cast <std::uint8_t>(c * 3 / 4), 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(111 - i),
                                       neutrino::from_vga6(c, static_cast <std::uint8_t>(c * 3 / 4), 0));

            // Neon Mint
            canvas().set_palette_color(static_cast <std::uint8_t>(120 + i),
                                       neutrino::from_vga6(0, c, static_cast <std::uint8_t>(c / 2)));
            canvas().set_palette_color(static_cast <std::uint8_t>(141 - i),
                                       neutrino::from_vga6(0, c, static_cast <std::uint8_t>(c / 2)));

            // Brilliant White
            canvas().set_palette_color(static_cast <std::uint8_t>(150 + i), neutrino::from_vga6(c, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(171 - i), neutrino::from_vga6(c, c, c));
        }
    }

    // The constellation lines' colour (index 200)
    canvas().set_palette_color(200, neutrino::from_vga6(10, 15, 25));

    // Meteor trail colors (index 210..220)
    for (int i = 0; i <= 10; ++i) {
        const std::uint8_t c = static_cast <std::uint8_t>(i * 6);
        canvas().set_palette_color(static_cast <std::uint8_t>(210 + i),
                                   neutrino::from_vga6(c, c, static_cast <std::uint8_t>(euler::min(63, c + 3))));
    }
}

void blinking_stars_effect::reset_stars() {
    m_stars.resize(max_stars);
    for (std::size_t i = 0; i < max_stars; ++i) {
        m_stars[i] = star{
            .pos = {0, 0},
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
    const auto [sin_a, cos_a] = euler::sincos(angle);

    m_meteors.push_back(meteor{
        .pos = {m_rng.between(50.0f, 270.0f), m_rng.between(0.0f, 60.0f)},
        .velocity = {-cos_a * speed, sin_a * speed},
        .life = 1.0f,
        .active = true
    });
}

void blinking_stars_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_sky_mode = cycle(m_sky_mode, 2);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 3);
        init_palette();
    }

    if (in.pressed(neutrino::key::s)) {
        spawn_meteor();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        m_star_count = euler::min(max_stars, m_star_count + 20);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        m_star_count = euler::max(std::size_t{40}, m_star_count - 20);
    }

    // Occasional natural shooting stars
    m_meteor_timer += delta;
    if (m_meteor_timer > 4.5f) {
        spawn_meteor();
        m_meteor_timer = 0.0f;
    }

    // Update meteors
    for (auto& m : m_meteors) {
        if (!m.active) continue;
        m.pos += m.velocity * delta;
        m.life -= delta * 1.6f;
        if (m.life <= 0.0f || m.pos.x < 0.0f || m.pos.y > 200.0f) {
            m.active = false;
        }
    }
    std::erase_if(m_meteors, [](const meteor& m) { return !m.active; });

    // Update stars (Authentic STARS2.PAS lifecycle)
    const std::size_t count = m_star_count;
    for (std::size_t i = 0; i < count; ++i) {
        auto& s = m_stars[i];
        if (!s.active) {
            s.duration--;
            if (s.duration < 0) {
                s.active = true;
                s.phase = 0;
                s.color_group = m_rng.between(0, 5) * 30;
                s.pos = neutrino::point{m_rng.between(2, 312), m_rng.between(2, 192)};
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

void blinking_stars_effect::draw() {
    canvas().clear(0);

    // Mode 1: Constellation Lines between nearby bright twinkling stars
    if (m_sky_mode == 1) {
        constexpr int max_dist_sq = 45 * 45;
        const std::size_t count = m_star_count;

        for (std::size_t i = 0; i < count; ++i) {
            const auto& s1 = m_stars[i];
            if (!s1.active || s1.phase < 5 || s1.phase > 15) continue;

            for (std::size_t j = i + 1; j < count; ++j) {
                const auto& s2 = m_stars[j];
                if (!s2.active || s2.phase < 5 || s2.phase > 15) continue;

                const int dist_sq = euler::length_squared(euler::vec2i{s2.pos.x - s1.pos.x, s2.pos.y - s1.pos.y});

                if (dist_sq < max_dist_sq && dist_sq > 16) {
                    canvas().draw_line(s1.pos.x + 2, s1.pos.y + 2, s2.pos.x + 2, s2.pos.y + 2, 200);
                }
            }
        }
    }

    // Render active twinkling stars (Authentic bitmask stamp)
    const std::size_t count = m_star_count;
    WITH_PIXELS(canvas(), px) {
        for (std::size_t i = 0; i < count; ++i) {
            const auto& s = m_stars[i];
            if (!s.active) continue;

            const std::size_t mask_idx = (s.phase > 10) ? 1 : 0;
            const footprint mask{5, 5, {0, 0}, k_bitmasks[mask_idx]};

            // STARS2.PAS formula: bitmask[phase > 10, x, y] + col + phase
            const int base = s.color_group + s.phase;
            stamp(px, s.pos, mask, [base](std::uint8_t, std::uint8_t mask_val) {
                return static_cast <std::uint8_t>((mask_val + base) & 0xFF);
            });
        }
    }

    // Render shooting star streaks
    for (const auto& m : m_meteors) {
        if (!m.active) continue;
        // The tail: where the meteor was 0.08 s ago
        const euler::point2 <float> tail = m.pos - m.velocity * 0.08f;

        const int x0 = static_cast <int>(m.pos.x);
        const int y0 = static_cast <int>(m.pos.y);
        // The tail may reach above the screen, so its end is floored, not truncated
        const euler::point2 <int> end = euler::floor(tail);

        canvas().draw_line(x0, y0, end.x, end.y, static_cast <std::uint8_t>(210 + static_cast <int>(m.life * 10.0f)));
        canvas().draw_point(x0, y0, 180); // White-hot meteor head
    }
}

namespace {
const registration card{{
    .number = 32,
    .name = "Blinking / Twinkling Stars",
    .summary = "Stars twinkling in constellations",
    .original_file = "STARS2.PAS (Bas van Gaalen, 1995)",
    .author = "Bas van Gaalen",
    .math_formula = "L(t) = f(phase); bitmask[phase > 10, x, y]; P = bitmask + col + phase",
    .description = "Asynchronous twinkling stars with 20-phase luminance envelopes, dual 5x5 flare bitmasks, and "
                   "constellation graphs.",
    .controls_hint = "Space: Sky Mode | +/-: Star Count | S: Shooting Star | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <blinking_stars_effect>();
    }}};
} // namespace

} // namespace demoscene
