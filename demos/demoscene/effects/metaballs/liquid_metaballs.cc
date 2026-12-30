#include "metaballs.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"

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
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own metaballs, not a port: a scalar potential field in three styles.
 *
 * Demonstrates:
 * - Real-time potential summation: V(x, y) = Σ R_i² / (||p - p_i||² + ε).
 * - Organic fluid merging and splitting without explicit geometry.
 * - Continuous iridescent equipotential mapping, thresholding, and contour bands.
 * - Multi-harmonic Lissajous orbits and liquid metal chrome shading.
 */
class liquid_metaballs final : public canvas_effect {
public:
    liquid_metaballs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "V(x,y) = Σ R_i² / ((x-x_i)² + (y-y_i)² + ε); V ≥ V_iso";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: organic scalar potential field metaballs merging and dividing in real-time "
               "with iridescent shading.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct metaball {
        euler::vec2 <float> pos;
        float radius = 28.0f;
    };

    void init_palette();
    void reset_balls();

    std::vector <metaball> m_balls;

    float m_time = 0.0f;
    float m_speed = 1.0f;
    float m_threshold = 1.0f;
    int m_mode = 0;         // 0 = Continuous Iridescent, 1 = Solid Organic Blob, 2 = Equipotential Contours
    int m_color_theme = 0;  // 0 = Liquid Chrome, 1 = Synthwave Magenta, 2 = Emerald Acid
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Liquid Chrome: Steel blue -> Shimmering silver -> Blinding specular highlight
constexpr neutrino::palette_stop liquid_chrome[] = {
    {0, {20, 30, 50}}, {166, {180, 205, 255}}, {255, {255, 255, 255}}
};
// Synthwave Magenta: Deep violet -> Electric neon pink -> Ice white
constexpr neutrino::palette_stop synthwave_magenta[] = {
    {0, {60, 0, 90}}, {152, {239, 30, 229}}, {153, {255, 30, 230}}, {255, {255, 255, 255}}
};
// Emerald Acid / Toxic Slime: Dark moss -> Radiant lime green -> Blinding white
constexpr neutrino::palette_stop emerald_acid[] = {
    {0, {0, 40, 20}}, {152, {40, 229, 70}}, {153, {40, 255, 70}}, {255, {255, 255, 255}}
};
constexpr std::array <palette_theme, 3> themes{liquid_chrome, synthwave_magenta, emerald_acid};

// The five balls' organic paths about the screen's centre
constexpr std::array <orbit_params, 5> ball_paths{{
    {.x = {.centre = 160.0f, .amplitude = 70.0f, .rate = 1.3f},
     .y = {.centre = 100.0f, .amplitude = 45.0f, .rate = 1.7f, .shape = wave::cosine}},
    {.x = {.centre = 160.0f, .amplitude = 80.0f, .rate = 0.9f, .shape = wave::cosine},
     .y = {.centre = 100.0f, .amplitude = 40.0f, .rate = 1.4f}},
    {.x = {.centre = 160.0f, .amplitude = 65.0f, .rate = 1.8f, .phase = 1.2f},
     .y = {.centre = 100.0f, .amplitude = 50.0f, .rate = 1.1f, .phase = 0.8f, .shape = wave::cosine}},
    {.x = {.centre = 160.0f, .amplitude = 85.0f, .rate = 1.5f, .phase = -0.5f, .shape = wave::cosine},
     .y = {.centre = 100.0f, .amplitude = 35.0f, .rate = 2.1f, .phase = 1.4f}},
    {.x = {.centre = 160.0f, .amplitude = 55.0f, .rate = 2.3f, .phase = -1.0f},
     .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 0.8f, .phase = -0.4f, .shape = wave::cosine}},
}};

} // namespace

liquid_metaballs::liquid_metaballs() {
    reset();
}

void liquid_metaballs::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(6, 8, 16)); // Deep space background
}

void liquid_metaballs::reset_balls() {
    m_balls.clear();
    // 5 metaballs of varied radii; step() moves each on its own orbit
    m_balls.push_back({{160.0f, 100.0f}, 36.0f});
    m_balls.push_back({{160.0f, 100.0f}, 32.0f});
    m_balls.push_back({{160.0f, 100.0f}, 28.0f});
    m_balls.push_back({{160.0f, 100.0f}, 34.0f});
    m_balls.push_back({{160.0f, 100.0f}, 26.0f});
}

void liquid_metaballs::reset() {
    m_color_theme = 0;
    init_palette();
    reset_balls();
    canvas().clear(0);
    m_time = 0.0f;
    m_speed = 1.0f;
    m_threshold = 1.0f;
    m_mode = 0;
}

void liquid_metaballs::step(float delta, const neutrino::input_snapshot& in) {
    // The orbits' rates are all whole multiples of 0.1 rad/s, so the clock they read repeats
    // after 2π / 0.1 = 20π and wraps by that
    m_time = euler::mod(m_time + delta * m_speed, 10.0f * euler::constants <float>::two_pi);

    // Harmonically orbit the 5 metaballs in organic paths
    for (std::size_t i = 0; i < ball_paths.size(); ++i) {
        m_balls[i].pos = orbit(m_time, ball_paths[i]).vec();
    }

    if (in.pressed(neutrino::key::m)) {
        m_mode = cycle(m_mode, 3);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    m_threshold = euler::clamp(
        m_threshold + 0.8f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.4f, 2.5f);

    m_speed = euler::clamp(m_speed + 1.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 0.2f, 3.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void liquid_metaballs::draw() {
    canvas().clear(0);

    // Each ball's position and radius squared
    struct source {
        euler::vec2 <float> pos;
        float r2;
    };
    std::vector <source> sources;
    sources.reserve(m_balls.size());
    for (const metaball& ball : m_balls) {
        sources.push_back({ball.pos, (ball.radius * ball.radius) * m_threshold});
    }

    constexpr float eps = 16.0f;

    // The field at each 2x2 block's top left pixel
    WITH_PIXELS(canvas(), px) {
        shade_blocks(px, neutrino::dim{2, 2}, [&](int x, int y) {
            const euler::vec2 <float> p{static_cast <float>(x), static_cast <float>(y)};

            // Potential summation: V(x, y) = Σ R_i² / (dx² + dy² + ε)
            float potential = 0.0f;
            for (const source& s : sources) {
                potential += s.r2 / (euler::distance_squared(s.pos, p) + eps);
            }

            std::uint8_t col = 0;

            switch (m_mode) {
            case 0: {
                // Continuous Iridescent Isosurface
                if (potential > 0.35f) {
                    const int val = static_cast <int>((potential - 0.35f) * 110.0f);
                    col = static_cast <std::uint8_t>(euler::clamp(val + 1, 1, 255));
                }
                break;
            }
            case 1: {
                // Solid Organic Blob with Specular Rim
                if (potential >= 1.0f) {
                    const float rim = euler::abs(potential - 1.0f);
                    if (rim < 0.12f) {
                        col = 255; // Specular edge rim
                    } else {
                        const int interior =
                            static_cast <int>(140.0f + euler::min(115.0f, (potential - 1.0f) * 40.0f));
                        col = static_cast <std::uint8_t>(interior);
                    }
                }
                break;
            }
            case 2: {
                // Equipotential Contour Rings
                const float ring = euler::sin(potential * 7.0f);
                if (potential > 0.4f && ring > 0.4f) {
                    const int val = static_cast <int>(ring * 200.0f + 40.0f);
                    col = static_cast <std::uint8_t>(euler::clamp(val, 1, 255));
                }
                break;
            }
            default:
                break;
            }

            return col;
        });
    }
}

std::unique_ptr <effect_base> make_liquid_metaballs() {
    return std::make_unique <liquid_metaballs>();
}

} // namespace demoscene
