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
 * @brief Water: the wave equation stepped on a grid of heights, and a floor seen through the
 *        surface, shifted by its slope.
 *
 * Two buffers hold the surface's heights at the last two steps. 60 times a second each inner
 * cell's next height is half the sum of its four neighbours' now, less its own of the step
 * before, times a damping d: a discrete wave equation, written over the older buffer, and the
 * buffers are then swapped. Each pixel shows the tiled floor moved back by r times the slope, the
 * height's differences across the cell from left to right and from top to bottom, so the waves
 * bend the floor as water does; where the squared slope passes 0.08 the floor's index is raised
 * by 90 times it, which lights the waves where they are steepest. A drop pushes the surface down
 * in a circle, deepest at its middle, a quarter of a cosine wave from the middle to the rim.
 *
 * After: the gallery's own, after the idea of water.cpp (Johan Gardhage) and Tran's symwater;
 * not a translation. Rain falls four drops a second; Space drops a large one at the ripple point,
 * the arrows move the point and drop small ones as it goes, W and S change the damping, C the
 * colours (blue, green, red), and R starts over.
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

    std::vector <float> m_heights;
    std::vector <float> m_older_heights;
    std::vector <std::uint8_t> m_background;

    float m_damping = 0.985f;
    float m_refraction = 16.0f;
    euler::point2 <float> m_ripple{160.0f, 100.0f};
    int m_theme = 0; // 0 = blue, 1 = green, 2 = red
    static constexpr std::uint64_t rain_seed = 1994;
    neutrino::random_generator m_rng{rain_seed}; // the same raindrops every run, and after R
    float m_rain_timer = 0.0f;
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Blue: dark blue to cyan to white
constexpr neutrino::palette_stop blue[] = {
    {0, {0, 30, 70}}, {165, {40, 199, 254}}, {166, {41, 200, 255}}, {255, {255, 255, 255}}
};
// Green: dark green to jade to white
constexpr neutrino::palette_stop green[] = {
    {0, {0, 40, 30}}, {165, {50, 219, 120}}, {166, {51, 220, 120}}, {255, {255, 255, 255}}
};
// Red: dark red to orange-red to pale yellow
constexpr neutrino::palette_stop red_yellow[] = {{0, {60, 0, 0}}, {140, {255, 50, 15}}, {255, {255, 255, 195}}};

constexpr std::array <palette_theme, 3> themes{blue, green, red_yellow};

} // namespace

water_effect::water_effect()
    : m_heights(screen_pixel_count, 0.0f)
    , m_older_heights(screen_pixel_count, 0.0f)
    , m_background(screen_pixel_count, 0)
{
    generate_background();
    reset();
}

void water_effect::generate_background() {
    // The floor: tiles of 16 pixels in two shades, under rings about the middle
    shade_pixels(pixel_rows(m_background, screen_width), [](int x, int y) -> std::uint8_t {
        const bool border = (x % 16 == 0) || (y % 16 == 0);

        // The lines between the tiles
        if (border) {
            return 10;
        }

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
                m_heights[py * screen_width + px] -= depth * falloff;
            }
        }
    }
}

void water_effect::reset() {
    m_theme = 0;
    init_palette();
    std::fill(m_heights.begin(), m_heights.end(), 0.0f);
    std::fill(m_older_heights.begin(), m_older_heights.end(), 0.0f);
    m_damping = 0.985f;
    m_refraction = 16.0f;
    m_ripple = euler::point2 <float>{160.0f, 100.0f};
    reset_time();
    m_rain_timer = 0.0f;
    m_rng.seed(rain_seed);

    // A first drop in the middle
    drop_splash(160, 100, 350.0f, 6);
}

void water_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Rain: a drop every 0.25 s; the time past a drop counts towards the next
    m_rain_timer += delta;
    if (m_rain_timer >= 0.25f) {
        m_rain_timer -= 0.25f;
        const int rx = m_rng.between(20, screen_width - 21);
        const int ry = m_rng.between(20, screen_height - 21);
        drop_splash(rx, ry, 280.0f, 4);
    }

    // The arrows move the ripple point, dropping as it goes
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        const euler::point2 <float> moved_to = m_ripple + 120.0f * delta * arrows;
        m_ripple = euler::point2 <float>{euler::clamp(moved_to.x, 10.0f, 310.0f),
                                        euler::clamp(moved_to.y, 10.0f, 190.0f)};
        drop_splash(static_cast <int>(m_ripple.x), static_cast <int>(m_ripple.y), 180.0f, 3);
    }

    if (in.pressed(neutrino::key::space)) {
        drop_splash(static_cast <int>(m_ripple.x), static_cast <int>(m_ripple.y), 450.0f, 7);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, static_cast <int>(themes.size()));
        init_palette();
    }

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

    // The wave's step, the next heights written over the older ones
    float* h1 = m_heights.data();
    float* h2 = m_older_heights.data();

    for (int y = 1; y < h - 1; ++y) {
        const int row = y * w;
        for (int x = 1; x < w - 1; ++x) {
            const int idx = row + x;
            h2[idx] = ((h1[idx - 1] + h1[idx + 1] + h1[idx - w] + h1[idx + w]) * 0.5f - h2[idx]) * m_damping;
        }
    }

    // Each pixel shows the floor shifted by the slope, brighter where it is steep
    const std::uint8_t* bg = m_background.data();

    WITH_PIXELS(canvas(), px) {
        // Inside the one-pixel border, whose pixels lack a neighbour on a side
        shade_pixels(px, neutrino::rect{1, 1, w - 2, h - 2}, [&](int x, int y) -> std::uint8_t {
            const int idx = y * w + x;

            // The slope: the differences of the heights on either side, across and down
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

    std::swap(m_heights, m_older_heights);
}

void water_effect::draw() {

}

namespace {
const registration card{{
    .number = 22,
    .name = "2D Wave Equation Water",
    .summary = "Water waves spreading and refracting",
    .original_file = "the gallery's own, after water.cpp / symwater (1990s Demoresearch)",
    .author = "the gallery, after Johan Gardhage & Tran",
    .math_formula = "h_{t+1} = (½·(sum of h_t's 4 neighbours) - h_{t-1})·d; (x', y') = (x, y) - r·∇h",
    .description = "Waves spreading on a grid of heights from drops of rain, the tiled floor below seen through them "
                   "shifted by their slope, the crests lit.",
    .controls_hint = "Space: Splash Drops | Arrows: Move Ripple | W/S: Viscosity | C: Pool Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <water_effect>();
    }}};
} // namespace

} // namespace demoscene
