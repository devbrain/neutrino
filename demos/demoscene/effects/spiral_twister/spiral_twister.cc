#include "spirals.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/complex/complex.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own twister, spiral and ribbon, not ports of SPIRAL or SCR_SPRL.
 *
 * Demonstrates:
 * - A twisting column, Phong-shaded: each face's normal interpolated and lit per pixel.
 * - Archimedean polar spiral vortex evaluated via euler::complex<float>.
 * - Amiga-style sine ribbon with a cylindrical shading profile.
 * - Switchable palette themes and real-time shading.
 */
class spiral_twister final : public canvas_effect {
public:
    spiral_twister();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "θ(y,t) = ω·t + y·k_t + A·sin(k_w·y); r = |z|, θ = arg(z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a 3D twisting column, an Archimedean polar spiral vortex and a sine ribbon.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void render_twister_column();
    void render_polar_spiral();
    void render_sine_ribbon();

    float m_rot_speed = 2.4f;
    float m_angle = 0.0f; // the column's turn, m_rot_speed summed, within one turn
    float m_twist_rate = 0.035f;

    int m_mode = 0;         // 0 = 3D Twister Column, 1 = Polar Spiral Vortex, 2 = Amiga Sine Ribbon
    int m_palette_theme = 0; // 0 = Amiga Copper Rainbow, 1 = Cyberpunk Neon, 2 = Solar Flame
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Amiga Classic 4-Face Copper Twister Palette (4 ramps of 64 colors)
constexpr neutrino::palette_stop amiga_four_face[] = {
    {0, {0, 30, 80}}, {63, {40, 210, 255}},     // Face 0: Cyan / Electric Ice Blue (1..63)
    {64, {80, 0, 70}}, {127, {255, 40, 210}},   // Face 1: Neon Magenta / Hot Pink (64..127)
    {128, {100, 50, 0}}, {191, {255, 225, 30}}, // Face 2: Golden Amber / Solar Flame (128..191)
    {192, {20, 90, 30}}, {255, {100, 255, 90}}, // Face 3: Emerald Lime Green (192..255)
};
// Cyberpunk Synthwave: Deep Violet -> Magenta -> Pure White
constexpr neutrino::palette_stop cyberpunk_synthwave[] = {
    {0, {40, 0, 80}}, {127, {219, 30, 229}}, {128, {220, 31, 230}}, {255, {255, 255, 255}}
};
// Solar Gold & Magma: Crimson -> Fiery Gold -> Blinding White
constexpr neutrino::palette_stop solar_gold_magma[] = {{0, {80, 0, 0}}, {153, {255, 140, 15}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 3> themes{amiga_four_face, cyberpunk_synthwave, solar_gold_magma};

} // namespace

spiral_twister::spiral_twister() {
    reset();
}

void spiral_twister::init_palette() {
    set_palette_gradient(canvas(), themes[m_palette_theme]);
    canvas().set_palette_color(0, neutrino::color(4, 6, 12)); // Deep midnight backdrop
}

void spiral_twister::reset() {
    m_rot_speed = 2.4f;
    m_angle = 0.0f;
    m_twist_rate = 0.035f;
    m_mode = 0;
    m_palette_theme = 0;
    reset_time();
    init_palette();
    canvas().clear(0);
}

void spiral_twister::step(float delta, const neutrino::input_snapshot& in) {
    // The column turns at its speed; a change of speed changes how fast it turns, not where it is
    m_angle = euler::mod(m_angle + m_rot_speed * delta, euler::constants <float>::two_pi);

    // Cycle Display Mode
    if (in.pressed(neutrino::key::m)) {
        m_mode = cycle(m_mode, 3);
        canvas().clear(0);
    }

    // Cycle Color Theme
    if (in.pressed(neutrino::key::c)) {
        m_palette_theme = cycle(m_palette_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    // Twist Rate Controls
    m_twist_rate = euler::clamp(
        m_twist_rate + 0.04f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.005f, 0.09f);

    // Rotation Speed Controls
    m_rot_speed = euler::clamp(
        m_rot_speed + 2.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), -8.0f, 8.0f);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void spiral_twister::render_twister_column() {
    canvas().clear(0);

    constexpr float half_pi = euler::constants <float>::half_pi;

    // Scanline-by-scanline 3D twister column rasterization
    WITH_PIXELS(canvas(), px) {
        for (int y = 0; y < screen_height; ++y) {
            const auto row = px.row(y);
            const float fy = static_cast <float>(y);

            // Sinusoidal column centerline wobble (S-curve)
            const float cx = 160.0f + 32.0f * euler::sin(fy * 0.024f + time() * 1.8f)
                             + 12.0f * euler::cos(fy * 0.045f - time() * 2.2f);
            const float radius = 55.0f + 16.0f * euler::cos(fy * 0.032f - time() * 1.4f);

            // Twist angle at scanline y
            const float angle = m_angle + fy * m_twist_rate
                              + 0.45f * euler::sin(fy * 0.028f + time() * 2.1f);

            // 4 corners of the twisting square column
            float vx[4];
            for (int k = 0; k < 4; ++k) {
                const float a = angle + static_cast <float>(k) * half_pi;
                vx[k] = cx + radius * euler::cos(a);
            }

            // Render visible faces (normals pointing towards viewer: front-facing when vx[next] > vx[k])
            for (int k = 0; k < 4; ++k) {
                const int next_k = (k + 1) & 3;
                const float x0 = vx[k];
                const float x1 = vx[next_k];

                // Backface culling: face is visible to camera if x1 > x0
                if (x1 > x0) {
                    const int start_x = euler::max(0, static_cast <int>(x0));
                    const int end_x = euler::min(screen_width - 1, static_cast <int>(x1));
                    const float span = x1 - x0;
                    if (span < 1e-3f) continue;

                    const int base_col = (m_palette_theme == 0) ? (k * 64 + 1) : 1;
                    const int col_range = (m_palette_theme == 0) ? 62 : 254;

                    // Phong shading: the normal interpolated across the face and lit per pixel, the light and the
                    // viewer straight in front
                    const blinn_phong_params lighting{.ambient = 0.25f, .diffuse = 0.55f, .specular = 0.35f,
                                                      .exponent = 8.0f};
                    const float nx0 = (x0 - cx) / radius;
                    const float nx1 = (x1 - cx) / radius;

                    for (int x = start_x; x <= end_x; ++x) {
                        const float t = static_cast <float>(x - x0) / span;
                        const float nx = nx0 + (nx1 - nx0) * t;
                        const float nz = euler::sqrt(euler::max(1.0f - nx * nx, 0.0f));

                        // Specular highlight + diffuse lighting
                        const float shade = blinn_phong(euler::vec3 <float>{nx, 0.0f, nz}, lighting);
                        const auto color = static_cast <std::uint8_t>(base_col + static_cast <int>(shade * col_range));

                        row[static_cast <std::size_t>(x)] = color;
                    }
                }
            }
        }
    }
}

void spiral_twister::render_polar_spiral() {
    constexpr float pi = euler::constants <float>::pi;

    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [this](int x, int y) -> std::uint8_t {
            const float dy = static_cast <float>(y - 100);
            const float dx = static_cast <float>(x - 160);

            const euler::complex <float> z{dx, dy};
            const float r = z.abs();
            const float theta = z.arg().value();

            // Multi-arm Archimedean spiral formula
            const float spiral_arm = theta * (4.0f / pi) + (r * 0.12f) - (time() * 4.5f);
            const float ripple = euler::sin(spiral_arm) + 0.5f * euler::sin(r * 0.08f - time() * 3.0f);
            const float wave = 0.5f + 0.5f * euler::cos(theta * 3.0f + ripple * 2.0f);

            const int col_val = euler::clamp(static_cast <int>(wave * 230.0f + 20.0f), 1, 255);
            return static_cast <std::uint8_t>(col_val);
        });
    }
}

void spiral_twister::render_sine_ribbon() {
    canvas().clear(0);

    // Amiga Sine Ribbon Scroller (SPIRAL.PAS / SCR_SPRL.PAS)
    constexpr int ribbon_thickness = 26;

    WITH_PIXELS(canvas(), px) {
        for (int x = 0; x < screen_width; ++x) {
            const float fx = static_cast <float>(x);

            // Dynamic multi-frequency sine wave path
            const float base_y = 100.0f
                + 40.0f * euler::sin(fx * 0.024f + time() * 3.2f)
                + 18.0f * euler::cos(fx * 0.055f - time() * 2.1f);

            const int cy = static_cast <int>(base_y);

            for (int dy = -ribbon_thickness / 2; dy <= ribbon_thickness / 2; ++dy) {
                const int py = cy + dy;
                if (py < 0 || py >= screen_height) continue;

                const float v = static_cast <float>(dy + ribbon_thickness / 2) / static_cast <float>(ribbon_thickness);
                const float shade = euler::sin(v * euler::constants <float>::pi); // Cylindrical profile

                // Color from the cylindrical shade across the ribbon
                const int color_idx = static_cast <int>(shade * 200.0f + 40.0f);
                const std::uint8_t col = static_cast <std::uint8_t>(euler::clamp(color_idx, 1, 255));

                px.row(py)[static_cast <std::size_t>(x)] = col;
            }

            // Ribbon highlight ridge
            if (cy >= 0 && cy < screen_height) {
                px.row(cy)[static_cast <std::size_t>(x)] = 255;
            }
        }
    }
}

void spiral_twister::draw() {
    switch (m_mode) {
    case 0:
        render_twister_column();
        break;
    case 1:
        render_polar_spiral();
        break;
    case 2:
        render_sine_ribbon();
        break;
    default:
        break;
    }
}

std::unique_ptr <effect_base> make_spiral_twister() {
    return std::make_unique <spiral_twister>();
}

} // namespace demoscene
