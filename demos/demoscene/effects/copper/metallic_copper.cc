#include "coppers.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Raster bars drawn in pixels: each scanline's brightness the sum of the bars over it,
 *        each bar bright near its top like a lit cylinder, over a floor that mirrors them.
 *
 * Each frame every bar, 2 to 10 of them, is centred at 65 + A·sin(ωt + φ) + (A/4)·cos(0.6ωt).
 * Each of its lines adds 0.75 of its profile to its scanline's brightness: a quarter sine up to
 * the peak 35% of the way down the bar, a quarter cosine down to its bottom. Where bars cross the
 * sums add, so the crossings glow. A pixel above the horizon, row 135, is that brightness times
 * 1 - 0.35·((x - 160)/160)², darker towards the sides, as an entry of a 255-colour ramp. Below
 * it, floor row y mirrors row 134 - 0.95·(y - 135), dimmed from 0.55 at the horizon to 0.2 at
 * the bottom, and grid lines, every 8 rows and in columns that close up towards the horizon, add
 * 0.15.
 *
 * The gallery's own. Up and Down change the number of bars, Left and Right the speed, P the
 * palette (copper through amber to white, blue to cyan, magenta and purple, or a hue wheel), M turns the floor
 * on and off, R starts again.
 */
class metallic_copper final : public canvas_effect {
public:
    metallic_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "y_i(t) = mid_y + A_i · sin(ω_i t + φ_i); RGB(y) = Σ bar_i(y)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: bars on sines whose brightness adds where they cross, drawn scanline by "
               "scanline over a mirror floor.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct bar_desc {
        float freq;
        float amp;
        float phase;
        int height;
    };

    void init_palette();

    std::vector <bar_desc> m_bars;

    float m_time = 0.0f;
    float m_speed = 1.0f;
    int m_bar_count = 6;
    enum class theme { copper_to_white, cyan_magenta_purple, hue_wheel, count };
    theme m_palette_theme = theme::copper_to_white;
    bool m_mirror_floor = true;
};

} // namespace

metallic_copper::metallic_copper() {
    // The ten bars: rate, swing, phase and height
    m_bars = {
        {1.2f, 48.0f, 0.0f,  20},
        {1.7f, 42.0f, 1.2f,  24},
        {0.9f, 52.0f, 2.5f,  18},
        {2.1f, 36.0f, 4.0f,  22},
        {1.4f, 45.0f, 5.1f,  20},
        {0.7f, 55.0f, 3.2f,  26},
        {1.9f, 38.0f, 0.8f,  16},
        {1.1f, 46.0f, 2.1f,  22},
        {2.4f, 32.0f, 4.7f,  18},
        {0.8f, 50.0f, 1.5f,  24},
    };

    reset();
}

void metallic_copper::init_palette() {
    switch (m_palette_theme) {
    case theme::copper_to_white:
        // 1..60: dark brown to copper (from entry 0, which the background then takes)
        // 61..180: copper to amber
        // 181..255: amber to white
        set_palette_gradient(canvas(), {{0, {30, 10, 5}}, {60, {120, 40, 20}},
                                        {61, {120, 40, 20}}, {180, {255, 180, 60}},
                                        {181, {255, 180, 60}}, {255, {255, 255, 255}}});
        break;
    case theme::cyan_magenta_purple:
        // 1..85: dark blue to cyan (from entry 0, which the background then takes)
        // 86..170: magenta to pink
        // 171..255: purple to white
        set_palette_gradient(canvas(), {{0, {0, 60, 120}}, {85, {40, 250, 255}},
                                        {86, {180, 0, 140}}, {170, {255, 40, 240}},
                                        {171, {120, 80, 255}}, {255, {255, 255, 255}}});
        break;
    case theme::hue_wheel:
        set_palette_curve(canvas(), 1, 255, hue_wheel);
        break;
    default:
        break;
    }
    canvas().set_palette_color(0, neutrino::color(5, 5, 15)); // the background, near black
}

void metallic_copper::reset() {
    m_time = 0.0f;
    m_speed = 1.0f;
    m_bar_count = 6;
    m_palette_theme = theme::copper_to_white;
    m_mirror_floor = true;
    init_palette();
}

void metallic_copper::step(float delta, const neutrino::input_snapshot& in) {
    // The bars' rates, each one and 0.6 of it, are all whole multiples of 0.02 rad/s, so the
    // clock they read repeats after 2π / 0.02 = 100π and wraps by that
    m_time = euler::mod(m_time + delta * m_speed, 50.0f * euler::constants <float>::two_pi);

    if (in.pressed(neutrino::key::up))   m_bar_count = euler::min(10, m_bar_count + 1);
    if (in.pressed(neutrino::key::down)) m_bar_count = euler::max(2, m_bar_count - 1);

    m_speed = euler::clamp(
        m_speed + 0.8f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 0.2f, 3.0f);

    if (in.pressed(neutrino::key::p)) {
        m_palette_theme = cycle(m_palette_theme, theme::count);
        init_palette();
    }

    if (in.pressed(neutrino::key::m)) {
        m_mirror_floor = !m_mirror_floor;
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void metallic_copper::draw() {
    canvas().clear(0);

    constexpr int horizon_y = 135;
    constexpr float mid_y = 65.0f;

    // Each scanline's brightness: the sum of the bars over it
    std::array <float, horizon_y> scanline_intensity{};
    scanline_intensity.fill(0.0f);

    for (int i = 0; i < m_bar_count; ++i) {
        const auto& bar = m_bars[static_cast <std::size_t>(i)];

        // The bar's centre: its swing round the middle, and a quarter of it again at 0.6 of its
        // rate
        const orbit_axis swing{.centre = mid_y, .amplitude = bar.amp, .rate = bar.freq, .phase = bar.phase};
        const float bar_y = orbit(m_time, swing) + (bar.amp * 0.25f) * euler::cos(bar.freq * 0.6f * m_time);

        const int top_y = static_cast <int>(euler::floor(bar_y - static_cast <float>(bar.height) * 0.5f));
        const int bot_y = top_y + bar.height;

        for (int y = top_y; y < bot_y; ++y) {
            if (y >= 0 && y < horizon_y) {
                // Across the bar: brightest 35% of the way down
                const float u = static_cast <float>(y - top_y) / static_cast <float>(bar.height);
                float profile = 0.0f;
                constexpr float half_pi = euler::constants <float>::half_pi;
                if (u < 0.35f) {
                    profile = euler::sin((u / 0.35f) * half_pi);
                } else {
                    profile = euler::cos(((u - 0.35f) / 0.65f) * half_pi);
                }

                scanline_intensity[static_cast <std::size_t>(y)] += profile * 0.75f;
            }
        }
    }

    WITH_PIXELS(canvas(), px) {
        // Above the horizon; scanlines without a bar stay dark
        shade_pixels(px, neutrino::rect{0, 0, screen_width, horizon_y},
                     [&scanline_intensity](int x, int y) -> std::optional <std::uint8_t> {
            const float intensity = scanline_intensity[static_cast <std::size_t>(y)];
            if (intensity <= 0.001f) {
                return std::nullopt;
            }

            // Darker towards the screen's sides
            const float nx = static_cast <float>(x - 160) / 160.0f;
            const float horiz_shade = 1.0f - 0.35f * (nx * nx);
            const float total = intensity * horiz_shade;

            return intensity_entry(total);
        });

        // Below the horizon, the floor
        if (m_mirror_floor) {
            shade_pixels(px, neutrino::rect{0, horizon_y, screen_width, screen_height - horizon_y},
                         [&scanline_intensity](int x, int y) -> std::optional <std::uint8_t> {
                const float depth = static_cast <float>(y - horizon_y + 1);
                // The row below the horizon mirrors the row above it, the next ones 0.95 of a
                // row apart
                const int src_y = horizon_y - 1 - static_cast <int>(static_cast <float>(y - horizon_y) * 0.95f);

                float reflect_intensity = 0.0f;
                if (src_y >= 0 && src_y < horizon_y) {
                    // Dim reflection with distance from the horizon
                    const float floor_height = static_cast <float>(screen_height - horizon_y);
                    const float damping = euler::max(0.0f, 0.55f - (depth / floor_height) * 0.35f);
                    reflect_intensity = scanline_intensity[static_cast <std::size_t>(src_y)] * damping;
                }

                // Grid lines: every 8 rows, and columns that close up towards the horizon
                const bool is_grid_h = ((y - horizon_y) % 8 == 0);
                const float nx = static_cast <float>(x - 160);
                const float perspective_x = nx / (depth * 0.08f + 0.5f);
                const bool is_grid_v = (euler::abs(euler::fmod(perspective_x, 30.0f)) < 1.0f);

                float final_intensity = reflect_intensity;
                if (is_grid_h || is_grid_v) {
                    final_intensity = euler::min(1.0f, final_intensity + 0.15f);
                }

                // Too dim a floor pixel stays dark
                if (final_intensity <= 0.005f) {
                    return std::nullopt;
                }
                return intensity_entry(final_intensity);
            });
        }
    }
}

std::unique_ptr <effect_base> make_metallic_copper() {
    return std::make_unique <metallic_copper>();
}

} // namespace demoscene
