#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A lens: a disc where each pixel shows the backdrop from a little nearer the disc's
 *        centre, by a table of offsets made once.
 *
 * For each pixel (x, y) of a disc of radius R = 32, counted from its centre, the table holds an
 * offset 0.45·(R - z) long in the pixel's direction from the centre, z = √(R² - x² - y²) the
 * height of a hemisphere over the pixel, truncated to whole pixels: none at the centre, where the
 * sphere is flat, and most at the rim, where it is steep. Each frame the backdrop is copied, and
 * each pixel inside the disc takes the backdrop's pixel that much nearer the centre, kept on the
 * screen; the ring just outside the disc is drawn in one colour as the rim. The lens swings on two
 * waves of their own rates, or follows the arrows.
 *
 * After: the gallery's own, after the idea of LENS.PAS (Bas van Gaalen); not a translation.
 * Arrows steer the lens, which stops its swing, Space starts and stops the swing, R resets.
 */
class lens_effect final : public canvas_effect {
public:
    lens_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void precompute_lens();
    void build_background();

    static constexpr int radius = 32;
    static constexpr int diameter = radius * 2;

    std::vector <std::int8_t> m_displacement_map; // diameter x diameter (Δx, Δy) pairs
    std::vector <std::uint8_t> m_background;      // the backdrop, 320x200

    euler::point2 <float> m_lens{160.0f, 100.0f};
    euler::radian <float> m_bounce_phase_x{0.0f};
    euler::radian <float> m_bounce_phase_y{1.5f};
    bool m_auto_bounce = true;
};

// The lens's own bounce, each coordinate on a phase of its own
constexpr orbit_axis bounce_x{.centre = 160.0f, .amplitude = 110.0f, .shape = wave::cosine};
constexpr orbit_axis bounce_y{.centre = 100.0f, .amplitude = 55.0f};

} // namespace

lens_effect::lens_effect()
    : m_displacement_map(diameter * diameter * 2, 0)
    , m_background(screen_pixel_count, 0)
{
    reset();
}

void lens_effect::precompute_lens() {
    // Each pixel's offset towards the centre, 0.45 of how far the hemisphere there lies below its top
    constexpr float r_sq = static_cast <float>(radius * radius);

    for (int dy = -radius; dy < radius; ++dy) {
        for (int dx = -radius; dx < radius; ++dx) {
            const float dist_sq = static_cast <float>(euler::length_squared(euler::vec2i{dx, dy}));
            const std::size_t idx = static_cast <std::size_t>((dy + radius) * diameter + (dx + radius)) * 2;

            if (dist_sq < r_sq) {
                const float z = euler::sqrt(r_sq - dist_sq);
                // Along the pixel's direction from the centre, none at the centre
                const float factor = (static_cast <float>(radius) - z) * 0.45f;
                const euler::vec2 <float> disp =
                    euler::normalize(euler::vec2 <float>{static_cast <float>(dx), static_cast <float>(dy)}) * factor;
                m_displacement_map[idx + 0] = static_cast <std::int8_t>(disp.x());
                m_displacement_map[idx + 1] = static_cast <std::int8_t>(disp.y());
            } else {
                m_displacement_map[idx + 0] = 0;
                m_displacement_map[idx + 1] = 0;
            }
        }
    }
}

void lens_effect::build_background() {
    // A checkerboard of 20-pixel squares with rings about the centre every 30 pixels
    shade_pixels(pixel_rows(m_background, screen_width), [](int x, int y) {
        const bool check = checker(x, y, 20);
        const float dist = euler::distance(euler::point2 <float>{160.0f, 100.0f},
                                           euler::point2 <float>{static_cast <float>(x), static_cast <float>(y)});

        std::uint8_t color_idx = check ? 20 : 10;

        if (static_cast <int>(dist) % 30 < 4) {
            color_idx = 45;
        }

        return color_idx;
    });
}

void lens_effect::reset() {
    m_lens = euler::point2 <float>{160.0f, 100.0f};
    m_bounce_phase_x = euler::radian <float>(0.0f);
    m_bounce_phase_y = euler::radian <float>(1.5f);
    m_auto_bounce = true;
    precompute_lens();
    build_background();

    // 0 black, 10 navy, 20 rust, 45 gold, 50..60 a brass ramp whose middle is the rim
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
    canvas().set_palette_color(10, neutrino::color(25, 35, 65));
    canvas().set_palette_color(20, neutrino::color(180, 70, 40));
    canvas().set_palette_color(45, neutrino::color(255, 200, 50));

    set_palette_gradient(canvas(), {{50, {180, 140, 40}}, {60, {255, 230, 140}}});
}

void lens_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_auto_bounce = !m_auto_bounce;
    }

    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        m_lens += 120.0f * delta * arrows;
        m_auto_bounce = false;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (m_auto_bounce) {
        // Each phase within one turn
        m_bounce_phase_x = euler::wrap_positive(m_bounce_phase_x + euler::radian <float>(1.5f * delta));
        m_bounce_phase_y = euler::wrap_positive(m_bounce_phase_y + euler::radian <float>(2.1f * delta));

        m_lens = euler::point2 <float>{orbit(m_bounce_phase_x.value(), bounce_x),
                                      orbit(m_bounce_phase_y.value(), bounce_y)};
    }

    m_lens.x = euler::clamp(m_lens.x, static_cast <float>(radius), static_cast <float>(screen_width - radius));
    m_lens.y = euler::clamp(m_lens.y, static_cast <float>(radius), static_cast <float>(screen_height - radius));
}

void lens_effect::draw() {
    WITH_PIXELS(canvas(), pixels) {
        copy_rows(pixels, m_background);

        const int origin_x = static_cast <int>(m_lens.x) - radius;
        const int origin_y = static_cast <int>(m_lens.y) - radius;

        constexpr int r_sq = radius * radius;

        // The rim reaches radius on every side: one column and row past the disc's table
        shade_pixels(pixels, neutrino::rect{origin_x, origin_y, diameter + 1, diameter + 1},
                     [&](int px, int py) -> std::optional <std::uint8_t> {
            const int dx = px - origin_x;
            const int dy = py - origin_y;
            const int rel_x = dx - radius;
            const int rel_y = dy - radius;
            const int dist_sq = euler::length_squared(euler::vec2i{rel_x, rel_y});

            if (dist_sq < r_sq) {
                const std::size_t disp_idx = static_cast <std::size_t>(dy * diameter + dx) * 2;
                const int sample_x = euler::clamp(px - m_displacement_map[disp_idx + 0], 0, screen_width - 1);
                const int sample_y = euler::clamp(py - m_displacement_map[disp_idx + 1], 0, screen_height - 1);

                const auto sample = static_cast <std::size_t>(sample_y * screen_width + sample_x);
                return m_background[sample];
            }
            if (dist_sq <= r_sq + (radius * 2)) {
                // The rim
                return std::uint8_t{55};
            }
            return std::nullopt;
        });
    }
}

namespace {
const registration card{{
    .number = 7,
    .name = "Spherical Refraction Lens",
    .summary = "A glass lens magnifying a scene",
    .original_file = "the gallery's own, after LENS.PAS (1994)",
    .author = "the gallery, after Bas van Gaalen",
    .math_formula = "z = √(R² - x² - y²); Δp = 0.45·(R - z); P_screen(c + d) = P_bg(c + d - Δp·d/|d|)",
    .description = "A lens over a checkerboard: each pixel of the disc shows the backdrop from nearer its centre, "
                   "by 0.45 of how far a hemisphere's surface there lies below its top.",
    .controls_hint = "Arrows: Steer Lens | Space: Toggle Auto-Bounce | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <lens_effect>();
    }}};
} // namespace

} // namespace demoscene
