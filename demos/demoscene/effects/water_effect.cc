#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief 2D Wave Equation Fluid Simulation with Optical Caustics and Refraction.
 *
 * Origin: Classic 1990s demo effect (Tran / Renaissance, popularized in retro-demoeffects).
 *
 * Demonstrates:
 * - Numerical integration of 2D discrete wave equation: h_{t+1} = (Σ h_neighbors / 2 - h_{t-1}) · damping.
 * - Refraction as a shift: each pixel shows the floor moved against the surface's slope ∇h.
 * - Procedural pool mosaic floor, brightened where the surface is steep.
 * - Interactive rain drops, viscosity controls, and fluid themes.
 */
class water_effect final : public canvas_effect {
public:
    water_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// What one frame of the 60 Hz display the effect was made on drew:
    /// the wave's step, and the refracted picture of it.
    void draw_frame();
    retrace_clock m_frames{60};                // that display's frames, a draw_frame() each

    void reset();
    void init_palette();
    void generate_background();
    void drop_splash(int x, int y, float depth, int radius);

    std::vector <float> m_height1;
    std::vector <float> m_height2;
    std::vector <std::uint8_t> m_background;

    float m_damping = 0.985f;
    float m_refraction = 16.0f;
    euler::point2 <float> m_ripple{160.0f, 100.0f};
    int m_theme = 0; // 0 = Azure Pool, 1 = Emerald Lagoon, 2 = Molten Lava
    static constexpr std::uint64_t rain_seed = 1994;
    neutrino::random_generator m_rng{rain_seed}; // the same raindrops every run, and after R
    float m_rain_timer = 0.0f;
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Caribbean Azure Pool: Deep indigo -> Vibrant cyan -> Sparkling white
constexpr neutrino::palette_stop azure_pool[] = {
    {0, {0, 30, 70}}, {165, {40, 199, 254}}, {166, {41, 200, 255}}, {255, {255, 255, 255}}
};
// Deep Emerald Lagoon: Dark moss -> Jade turquoise -> Sunlit white
constexpr neutrino::palette_stop emerald_lagoon[] = {
    {0, {0, 40, 30}}, {165, {50, 219, 120}}, {166, {51, 220, 120}}, {255, {255, 255, 255}}
};
// Molten Magma Pool: Obsidian black -> Crimson lava -> Blinding yellow heat
constexpr neutrino::palette_stop molten_magma[] = {{0, {60, 0, 0}}, {140, {255, 50, 15}}, {255, {255, 255, 195}}};

constexpr std::array <palette_theme, 3> themes{azure_pool, emerald_lagoon, molten_magma};

} // namespace

water_effect::water_effect()
    : m_height1(screen_pixel_count, 0.0f)
    , m_height2(screen_pixel_count, 0.0f)
    , m_background(screen_pixel_count, 0)
{
    generate_background();
    reset();
}

void water_effect::generate_background() {
    // Generate procedural pool tile floor mosaic
    shade_pixels(pixel_rows(m_background, screen_width), [](int x, int y) -> std::uint8_t {
        const bool border = (x % 16 == 0) || (y % 16 == 0);

        // Grout line
        if (border) {
            return 10;
        }

        // Tile shade with subtle radial medallion
        const float r = euler::length(euler::vec2 <float>{static_cast <float>(x - 160), static_cast <float>(y - 100)});
        const int tile_var = checker(x, y, 16) ? 20 : 35;
        const int pattern = static_cast <int>(euler::sin(r * 0.12f) * 12.0f);

        return static_cast <std::uint8_t>(euler::clamp(tile_var + pattern + 40, 20, 180));
    });
}

void water_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_theme]);
    canvas().set_palette_color(0, neutrino::color(4, 8, 16));
}

void water_effect::drop_splash(int cx, int cy, float depth, int radius) {
    for (int dy = -radius; dy <= radius; ++dy) {
        const int py = cy + dy;
        if (py < 1 || py >= screen_height - 1) continue;
        for (int dx = -radius; dx <= radius; ++dx) {
            const int px = cx + dx;
            if (px < 1 || px >= screen_width - 1) continue;

            const float dist2 = static_cast <float>(euler::length_squared(euler::vec2i{dx, dy}));
            const float r2 = static_cast <float>(radius * radius);
            if (dist2 <= r2) {
                const float falloff =
                    euler::cos(euler::sqrt(dist2) / static_cast <float>(radius) * euler::constants <float>::half_pi);
                m_height1[py * screen_width + px] -= depth * falloff;
            }
        }
    }
}

void water_effect::reset() {
    m_theme = 0;
    init_palette();
    std::fill(m_height1.begin(), m_height1.end(), 0.0f);
    std::fill(m_height2.begin(), m_height2.end(), 0.0f);
    m_damping = 0.985f;
    m_refraction = 16.0f;
    m_ripple = euler::point2 <float>{160.0f, 100.0f};
    reset_time();
    m_rain_timer = 0.0f;
    m_rng.seed(rain_seed);

    // Initial splash
    drop_splash(160, 100, 350.0f, 6);
}

void water_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Auto-rain droplets, one every 0.25 s; the time past a drop counts towards the next
    m_rain_timer += delta;
    if (m_rain_timer >= 0.25f) {
        m_rain_timer -= 0.25f;
        const int rx = m_rng.between(20, screen_width - 21);
        const int ry = m_rng.between(20, screen_height - 21);
        drop_splash(rx, ry, 280.0f, 4);
    }

    // Interactive ripple controls
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        const euler::point2 <float> moved_to = m_ripple + 120.0f * delta * arrows;
        m_ripple = euler::point2 <float>{euler::clamp(moved_to.x, 10.0f, 310.0f),
                                        euler::clamp(moved_to.y, 10.0f, 190.0f)};
        drop_splash(static_cast <int>(m_ripple.x), static_cast <int>(m_ripple.y), 180.0f, 3);
    }

    if (in.pressed(neutrino::key::space)) {
        drop_splash(static_cast <int>(m_ripple.x), static_cast <int>(m_ripple.y), 450.0f, 7);
    }

    // Theme cycle
    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    // Viscosity
    m_damping = euler::clamp(
        m_damping + 0.01f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 0.920f, 0.995f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    for (int i = m_frames.advance(neutrino::sim_duration(delta)); i > 0; --i) {
        draw_frame();
    }
}

void water_effect::draw_frame() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    // 1. 2D Wave equation simulation pass:
    // h2 = ((h1[x-1] + h1[x+1] + h1[y-1] + h1[y+1]) * 0.5 - h2) * damping
    float* h1 = m_height1.data();
    float* h2 = m_height2.data();

    for (int y = 1; y < h - 1; ++y) {
        const int row = y * w;
        for (int x = 1; x < w - 1; ++x) {
            const int idx = row + x;
            h2[idx] = ((h1[idx - 1] + h1[idx + 1] + h1[idx - w] + h1[idx + w]) * 0.5f - h2[idx]) * m_damping;
        }
    }

    // 2. Each pixel shows the floor shifted by the slope, brighter where it is steep
    const std::uint8_t* bg = m_background.data();

    WITH_PIXELS(canvas(), px) {
        // Inside the one-pixel border, whose pixels lack a neighbour on a side
        shade_pixels(px, neutrino::rect{1, 1, w - 2, h - 2}, [&](int x, int y) -> std::uint8_t {
            const int idx = y * w + x;

            // Surface gradient normal components
            const euler::vec2 <float> gradient{h2[idx + 1] - h2[idx - 1], h2[idx + w] - h2[idx - w]};

            // The shift, proportional to the slope, each component truncated
            const euler::vec2 <float> shift = gradient * m_refraction;
            const int rx = euler::clamp(x - static_cast <int>(shift.x()), 0, w - 1);
            const int ry = euler::clamp(y - static_cast <int>(shift.y()), 0, h - 1);

            std::uint8_t col = bg[ry * w + rx];

            // Brighter where the slope is steep
            const float crest = euler::length_squared(gradient);
            if (crest > 0.08f) {
                col = static_cast <std::uint8_t>(euler::min(255, col + static_cast <int>(crest * 90.0f)));
            }

            return col;
        });
    }

    // 3. Swap height buffers
    std::swap(m_height1, m_height2);
}

void water_effect::draw() {

}

namespace {
const registration card{{
    .number = 22,
    .name = "2D Wave Equation Water",
    .summary = "Water waves spreading and refracting",
    .original_file = "water.cpp / symwater (1990s Demoresearch)",
    .author = "Johan Gardhage & Tran",
    .math_formula = "h_{t+1} = (½∇²h_t - h_{t-1})·d; (x', y') = (x, y) - r·∇h",
    .description = "Real-time discrete wave equation fluid simulation with caustics, wave propagation, and refractive "
                   "ray-bending.",
    .controls_hint = "Space: Splash Drops | Arrows: Move Ripple | W/S: Viscosity | C: Pool Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <water_effect>();
    }}};
} // namespace

} // namespace demoscene
