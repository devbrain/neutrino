#include "blinking_stars.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"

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
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Twinkling stars made by palette bands: a star's cross is drawn at its band plus its
 *        phase, so stepping the phase alone brightens and fades it.
 *
 * The palette holds six bands of 30 entries: 1 to 10 rise in steps of 6 to 60, 11 to 20 fall
 * back, 21 to 30 are black. A star lights at a random place in a random band and steps its phase
 * from 0 to 19, one a step, 120 steps a second; each pixel of its 5 by 5 cross is the mask's
 * value (1, 3 or 6) plus the band and the phase, so the pixels run through the band's rise and
 * fall a few phases apart. After phase 10 the mask turns inside out, 6 at the arms' ends and 1
 * in the middle, so the ends go black first. Out, a star waits 5 to 35 steps and lights again
 * elsewhere. The screen is cleared each frame. In the second sky mode a line joins every two stars 4 to 45 pixels apart
 * while both are in phases 5 to 15. Every 4.5 seconds a shooting star starts near the top,
 * heading down and to the left, drawn as a line back to where it was 0.08 s before, in an entry
 * that dims as its life runs out, its head in the brightest.
 *
 * After: the gallery's own, after the idea of STARS2.PAS (Bas van Gaalen); not a translation. M
 * changes the sky mode, + and - the stars (40 to 300), S sends a shooting star, C changes the
 * colours, R starts again.
 */
class twinkling_constellations final : public canvas_effect {
public:
    twinkling_constellations();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P = bitmask[phase > 10, x, y] + col + phase, phase 0..19; lines between stars under 45 px apart";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own twinkling stars: stars in six colours, lines joining near ones, and "
               "shooting stars.";
    }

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

    int m_sky_mode = 0;      // 0 = stars, 1 = stars and constellation lines
    int m_theme = 0;         // 0 = STARS2's six colours, 1 = blue-white, 2 = pink, aqua, violet, amber, mint
    float m_meteor_timer = 0.0f;

    neutrino::random_generator m_rng{1995};
};

} // namespace

namespace {

// STARS2's two 5x5 crosses, row after row: the first up to phase 10, the second after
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

twinkling_constellations::twinkling_constellations() {
    reset();
}

void twinkling_constellations::reset() {
    canvas().clear(0);
    init_palette();
    reset_stars();
    m_meteors.clear();
}

void twinkling_constellations::init_palette() {
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));

    constexpr std::uint8_t f = 6; // the bands' step, as STARS2's

    if (m_theme == 0) { // STARS2's six colours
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
    } else if (m_theme == 1) { // blue-white in all six bands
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
    } else { // pink, aqua, violet, amber, mint and white; 21 to 30 stay black
        for (int i = 1; i <= 10; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(f * i);

            // Pink
            canvas().set_palette_color(static_cast <std::uint8_t>(i),
                                       neutrino::from_vga6(c, 0, static_cast <std::uint8_t>(c / 2)));
            canvas().set_palette_color(static_cast <std::uint8_t>(21 - i),
                                       neutrino::from_vga6(c, 0, static_cast <std::uint8_t>(c / 2)));

            // Aqua
            canvas().set_palette_color(static_cast <std::uint8_t>(30 + i), neutrino::from_vga6(0, c, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(51 - i), neutrino::from_vga6(0, c, c));

            // Violet
            canvas().set_palette_color(static_cast <std::uint8_t>(60 + i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(c / 2), 0, c));
            canvas().set_palette_color(static_cast <std::uint8_t>(81 - i),
                                       neutrino::from_vga6(static_cast <std::uint8_t>(c / 2), 0, c));

            // Amber
            canvas().set_palette_color(static_cast <std::uint8_t>(90 + i),
                                       neutrino::from_vga6(c, static_cast <std::uint8_t>(c * 3 / 4), 0));
            canvas().set_palette_color(static_cast <std::uint8_t>(111 - i),
                                       neutrino::from_vga6(c, static_cast <std::uint8_t>(c * 3 / 4), 0));

            // Mint
            canvas().set_palette_color(static_cast <std::uint8_t>(120 + i),
                                       neutrino::from_vga6(0, c, static_cast <std::uint8_t>(c / 2)));
            canvas().set_palette_color(static_cast <std::uint8_t>(141 - i),
                                       neutrino::from_vga6(0, c, static_cast <std::uint8_t>(c / 2)));

            // White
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

void twinkling_constellations::reset_stars() {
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

void twinkling_constellations::spawn_meteor() {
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

void twinkling_constellations::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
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

    // A shooting star every 4.5 seconds
    m_meteor_timer += delta;
    if (m_meteor_timer > 4.5f) {
        spawn_meteor();
        m_meteor_timer = 0.0f;
    }

    for (auto& m : m_meteors) {
        if (!m.active) continue;
        m.pos += m.velocity * delta;
        m.life -= delta * 1.6f;
        if (m.life <= 0.0f || m.pos.x < 0.0f || m.pos.y > 200.0f) {
            m.active = false;
        }
    }
    std::erase_if(m_meteors, [](const meteor& m) { return !m.active; });

    // An unlit star counts down to lighting, a lit one steps its phase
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

void twinkling_constellations::draw() {
    canvas().clear(0);

    // Sky mode 1: a line between every two stars 4 to 45 pixels apart, both in phases 5 to 15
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

    const std::size_t count = m_star_count;
    WITH_PIXELS(canvas(), px) {
        for (std::size_t i = 0; i < count; ++i) {
            const auto& s = m_stars[i];
            if (!s.active) continue;

            const std::size_t mask_idx = (s.phase > 10) ? 1 : 0;
            const footprint mask{5, 5, {0, 0}, k_bitmasks[mask_idx]};

            // As STARS2: bitmask[phase > 10, x, y] + col + phase
            const int base = s.color_group + s.phase;
            stamp(px, s.pos, mask, [base](std::uint8_t, std::uint8_t mask_val) {
                return static_cast <std::uint8_t>((mask_val + base) & 0xFF);
            });
        }
    }

    for (const auto& m : m_meteors) {
        if (!m.active) continue;
        // The tail: where the meteor was 0.08 s ago
        const euler::point2 <float> tail = m.pos - m.velocity * 0.08f;

        const int x0 = static_cast <int>(m.pos.x);
        const int y0 = static_cast <int>(m.pos.y);
        // The tail may reach above the screen, so its end is floored, not truncated
        const euler::point2 <int> end = euler::floor(tail);

        canvas().draw_line(x0, y0, end.x, end.y, static_cast <std::uint8_t>(210 + static_cast <int>(m.life * 10.0f)));
        canvas().draw_point(x0, y0, 220); // the head, in the trail's brightest entry
    }
}

std::unique_ptr <effect_base> make_twinkling_constellations() {
    return std::make_unique <twinkling_constellations>();
}

} // namespace demoscene
