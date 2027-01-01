#include "flags.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own waving cloth, not a port: a lattice of dots billowing in the wind.
 *
 * After Gardhage's dotflag.cpp.
 *
 * Demonstrates:
 * - An 80x50 grid of dots, each moved by travelling sine waves: nothing is simulated.
 * - Compound traveling wave equations across u and v: z = A·sin(k1·u - ω·t) + B·cos(k2·v + φ).
 * - Specular crest highlighting and perspective 3D depth cues.
 * - 4 flag patterns: Swedish Flag (original homage), Jolly Roger, Demoscene Banner, Holographic Pride.
 */
class waving_flag_effect final : public canvas_effect {
public:
    waving_flag_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z = A·sin(k1·u - ω·t) + B·cos(k2·v + φ); I_col = col_base + crest_specular";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a cloth of 80x50 dots moved by travelling sine waves, the crests of its "
               "waves lit.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    static constexpr int flag_cols = 80;
    static constexpr int flag_rows = 50;
    static constexpr int num_particles = flag_cols * flag_rows;

    struct Particle {
        euler::vec2 <float> base; // from the flag's corner at the pole
        std::uint8_t color[4]; // Colors for 4 flag themes
    };

    void init_palette();
    void build_flag();

    std::vector <Particle> m_particles;

    int m_flag_theme = 0; // 0=Swedish Flag, 1=Jolly Roger, 2=Demoscene, 3=Holographic
    float m_wave_amp = 22.0f;
    float m_wind_speed = 3.5f;
};

} // namespace

waving_flag_effect::waving_flag_effect() {
    init_palette();
    build_flag();
    reset();
}

void waving_flag_effect::init_palette() {
    // 1..31: Dark navy background gradient, from entry 0, which then turns black
    set_palette_gradient(canvas(), {{0, {0, 0, 30}}, {31, {15, 20, 75}}});
    canvas().set_palette_color(0, neutrino::color(0, 0, 0)); // Black

    // 32..63: Swedish Flag Blue (Deep Royal Blue to Sky Cyan)
    set_palette_gradient(canvas(), {{32, {0, 50, 140}}, {63, {50, 190, 255}}});

    // 64..95: Swedish Flag Yellow / Gold
    set_palette_gradient(canvas(), {{64, {180, 140, 0}}, {95, {255, 255, 60}}});

    // 96..127: Skull White / Silver
    set_palette_gradient(canvas(), {{96, {80, 80, 80}}, {127, {255, 255, 255}}});

    // 128..159: Pirate Charcoal / Black
    set_palette_gradient(canvas(), {{128, {15, 15, 15}}, {159, {60, 60, 60}}});

    // 160..191: Copper / Fiery Orange
    set_palette_gradient(canvas(), {{160, {160, 0, 0}}, {191, {255, 140, 40}}});

    // 192..255: Full Spectrum Rainbow Gradient, the channels a third of a turn apart
    set_palette_curve(canvas(), 192, 255, sine_rainbow{1.0f, 128.0f, 127.0f});
}

void waving_flag_effect::build_flag() {
    m_particles.resize(num_particles);

    for (int y = 0; y < flag_rows; ++y) {
        for (int x = 0; x < flag_cols; ++x) {
            const std::size_t idx = static_cast <std::size_t>(y * flag_cols + x);
            auto& p = m_particles[idx];

            p.base = euler::vec2 <float>{static_cast <float>(x) * 2.8f, static_cast <float>(y) * 2.4f - 60.0f};

            // Theme 0: Swedish Flag (Blue field with yellow cross)
            const bool swedish_cross = (x >= 24 && x <= 33) || (y >= 20 && y <= 27);
            p.color[0] = swedish_cross ? 75 : 40;

            // Theme 1: Jolly Roger (Dark field with skull & bones)
            const int dx = x - 40;
            const int dy = y - 25;
            const bool skull = (dx * dx * 1.2f + dy * dy <= 110.0f) ||
                               (euler::abs(dx) < 6 && dy >= 8 && dy <= 15) ||
                               (euler::abs(euler::abs(dx) - euler::abs(dy)) <= 2 &&
                                euler::length_squared(euler::vec2i{dx, dy}) < 360.0f);
            p.color[1] = skull ? 115 : 135;

            // Theme 2: Demoscene Copper Checkerboard
            const bool check = checker(x, y, 8);
            p.color[2] = check ? 175 : 110;

            // Theme 3: Holographic Pride Rainbow
            p.color[3] = static_cast <std::uint8_t>(192 + ((x + y * 2) % 64));
        }
    }
}

void waving_flag_effect::reset() {
    canvas().clear(0);
    m_wave_amp = 22.0f;
    m_wind_speed = 3.5f;
    reset_time();
}

void waving_flag_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_flag_theme = cycle(m_flag_theme, 4);
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_wind_speed = euler::clamp(
        m_wind_speed + 2.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 1.0f, 8.0f);

    m_wave_amp = euler::clamp(m_wave_amp + 15.0f * delta * held_plus_minus(in), 5.0f, 45.0f);
}

void waving_flag_effect::draw() {
    canvas().clear(0);

    constexpr int pole_x = 38;
    WITH_PIXELS(canvas(), px) {
        // 1. Draw subtle background vignette
        fill_rows(px, 0, screen_height, [](int y) { return static_cast <std::uint8_t>(1 + (y * 20 / screen_height)); });

        // 2. Draw vertical flagpole on left (x = 37..39)
        for (int y = 18; y < 192; ++y) {
            const auto row = px.row(y);
            row[pole_x - 1] = 110; // Dark chrome
            row[pole_x]     = 125; // Bright chrome highlight
            row[pole_x + 1] = 100;
        }
    }
    // Pole gold finial sphere at top
    canvas().draw_circle_fill(pole_x, 18, 4, 85); // Gold

    WITH_PIXELS(canvas(), px) {
        // The camera 240 from the flag's plane, looking at the screen's centre
        const perspective_params view{.focal = 240.0f, .camera = 240.0f, .min_depth = 10.0f};
        constexpr euler::point2 <float> origin{42.0f, 100.0f};

        // 3. Render Billowing Cloth Lattice
        for (const auto& p : m_particles) {
            const float u = p.base.x() / (static_cast <float>(flag_cols) * 2.8f);
            const float v = (p.base.y() + 60.0f) / 120.0f;

            // Wave amplitude scales with distance from pole: u^0.75 (zero at the pole)
            const float flutter = euler::pow(u, 0.75f) * m_wave_amp;

            // Traveling compound wave physics; the cosine of the first wave is its slope
            const auto [wave1, crest_derivative] = euler::sincos(u * 9.5f - time() * m_wind_speed);
            const float wave2 = euler::cos(v * 6.0f + u * 4.0f - time() * 2.2f);
            const float z = flutter * (wave1 * 0.75f + wave2 * 0.25f);

            // Lateral contraction due to billowing
            const float x_offset = -flutter * 0.28f * (wave1 * wave1);
            const float y_offset = euler::sin(u * 5.0f - time() * 2.8f) * (u * 10.0f);

            const euler::point2 <float> world = origin + p.base + euler::vec2 <float>{x_offset, y_offset};

            // The perspective divides about the screen's centre, where the camera looks
            const euler::vec2 <float> from_centre = world - view.centre;
            const std::optional <projected_point> projected =
                perspective(euler::vec3 <float>{from_centre.x(), from_centre.y(), z}, view);
            if (!projected) continue;
            const euler::point2 <int> at = euler::floor(projected->position);
            const int sx = at.x;
            const int sy = at.y;

            if (sx >= 0 && sx < screen_width && sy >= 0 && sy < screen_height) {
                // Specular wind crest highlight based on wave derivative
                const int highlight = static_cast <int>(euler::floor(crest_derivative * 8.0f));

                // The highlight moves along the colour's own ramp: 32 entries below 192, the rainbow's 64 above
                const int base_c = p.color[m_flag_theme];
                const int first = base_c < 192 ? base_c & ~31 : 192;
                const int last = base_c < 192 ? first + 31 : 255;
                const auto final_c =
                    static_cast <std::uint8_t>(euler::clamp(base_c + highlight, euler::max(first, 1), last));

                const auto row = px.row(sy);
                row[static_cast <std::size_t>(sx)] = final_c;

                // Draw 2x1 particle for foreground nodes
                if (u > 0.4f && crest_derivative > 0.5f && sx + 1 < screen_width) {
                    row[static_cast <std::size_t>(sx + 1)] = final_c;
                }
            }
        }
    }
}

std::unique_ptr <effect_base> make_waving_flag() {
    return std::make_unique <waving_flag_effect>();
}

} // namespace demoscene
