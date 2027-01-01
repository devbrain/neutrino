#include "rotozooms.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/coord_transform.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/matrix/matrix.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A rotozoomer: each pixel's place turned and scaled into a tiled texture, one added step a
 *        pixel.
 *
 * A pixel's texel is (u, v) = R(θ)·(x - 160, y - 100) / zoom + (u₀, v₀): its offset from the
 * screen's centre turned by the angle and shrunk by the zoom, then moved to the texel under the
 * centre. That is linear in x, so a row works out its first pixel's (u, v) and then adds the
 * matrix's first column, (cos θ, sin θ) / zoom, a pixel. The texture is 256 by 256 and both
 * coordinates are masked with 255, so it tiles the plane without end. The zoom breathes, the set
 * zoom times 1.2 + 0.5·sin 1.5t; the angle turns at the set speed, and (u₀, v₀) pans along
 * (cos θ/2, sin 0.7θ), at most 45 texels a second across and 35 down. The textures: a
 * checkerboard of 16-texel squares under a six-armed rosette, a circuit board, and concentric
 * diamonds.
 *
 * After: the gallery's own, after the idea of rotozoom.cpp (Johan Gardhage, Pierre-Jean Turpeau);
 * not a translation. Left and Right change the spin, Up and Down the zoom, T the texture, C the
 * colours, and R starts over.
 */
class rotozoomer final : public canvas_effect {
public:
    rotozoomer();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "[u, v]ᵀ = (1/z)·R(θ)·[x - x_c, y - y_c]ᵀ + [u₀, v₀]ᵀ";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a rotozoomer over three generated textures tiled without end, its zoom "
               "breathing as it turns and pans.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    enum class pattern { rosette_checkerboard, circuit_board, diamonds, count };
    void generate_texture(pattern which);

    std::vector <std::uint8_t> m_texture;

    euler::radian <float> m_angle{0.0f};
    float m_turn_speed = 0.8f;
    float m_zoom = 1.0f;
    euler::vec2 <float> m_centre_texel{0.0f, 0.0f}; // the texel at the screen's centre

    pattern m_pattern = pattern::rosette_checkerboard;
    int m_color_theme = 0; // 0: amber to cyan, 1: magenta to cyan, 2: green to pale yellow
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Mahogany to amber gold to cyan
constexpr neutrino::palette_stop orange_cyan[] = {
    {0, {60, 20, 0}}, {127, {254, 140, 30}}, {128, {255, 140, 31}}, {255, {135, 240, 255}}
};
// Deep purple to magenta to cyan
constexpr neutrino::palette_stop magenta_cyan[] = {
    {0, {50, 0, 80}}, {127, {239, 20, 200}}, {128, {239, 21, 255}}, {255, {40, 240, 255}}
};
// Dark moss to jade to pale yellow
constexpr neutrino::palette_stop lime[] = {
    {0, {0, 40, 20}}, {152, {30, 229, 60}}, {153, {30, 255, 60}}, {255, {255, 255, 240}}
};
constexpr std::array <palette_theme, 3> themes{orange_cyan, magenta_cyan, lime};

} // namespace

rotozoomer::rotozoomer()
    : m_texture(256 * 256, 0)
{
    reset();
}

void rotozoomer::generate_texture(pattern which) {
    constexpr int size = 256;
    const pixel_rows rows(m_texture, size);

    switch (which) {
    case pattern::rosette_checkerboard: {
        // A checkerboard of 16-texel squares, lightened and darkened by a six-armed rosette
        shade_pixels(rows, [](int x, int y) -> std::uint8_t {
            const euler::vec2 <float> d{static_cast <float>(x - 128), static_cast <float>(y - 128)};
            const bool check = !checker(x, y, 16);

            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();
            const float rosette = euler::cos(angle * 6.0f + r * 0.15f);

            int val = check ? 180 : 60;
            val += static_cast <int>(rosette * 40.0f);
            return static_cast <std::uint8_t>(euler::clamp(val, 10, 250));
        });
        break;
    }
    case pattern::circuit_board: { // A circuit board: traces on a 32-texel grid and on diagonals, pads, two chips
        shade_pixels(rows, [](int x, int y) -> std::uint8_t {
            int val = 25;
            if (x % 32 == 0 || y % 32 == 0 || ((x + y) % 48 == 0)) val = 120;
            if ((x % 32 < 6) && (y % 32 < 6)) val = 240; // Contact pads
            if (x >= 40 && x <= 90 && y >= 40 && y <= 90) val = 190; // IC chip
            if (x >= 150 && x <= 220 && y >= 140 && y <= 210) val = 210;

            return static_cast <std::uint8_t>(val);
        });
        break;
    }
    case pattern::diamonds: { // Concentric diamonds, each band of 24 rising and falling in brightness
        shade_pixels(rows, [](int x, int y) -> std::uint8_t {
            const int dy = euler::abs(y - 128);
            const int dx = euler::abs(x - 128);
            const int diamond = dx + dy;
            const int ring = diamond % 24;
            const int val = (ring < 12) ? (40 + ring * 12) : (220 - (ring - 12) * 12);
            return static_cast <std::uint8_t>(euler::clamp(val, 15, 245));
        });
        break;
    }
    default:
        break;
    }
}

void rotozoomer::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(8, 8, 14));
}

void rotozoomer::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    m_angle = euler::radian <float>(0.0f);
    m_turn_speed = 0.8f;
    m_zoom = 1.0f;
    m_centre_texel = euler::vec2 <float>{128.0f, 128.0f};
    reset_time();
    m_pattern = pattern::rosette_checkerboard;
    generate_texture(pattern::rosette_checkerboard);
}

void rotozoomer::step(float delta, const neutrino::input_snapshot& in) {
    // The zoom breathes with time() in draw(). The angle is read whole, at a half and at 0.7,
    // which all repeat after 20π, so it wraps by that
    m_angle = euler::radian <float>(
        euler::mod(m_angle.value() + m_turn_speed * delta, 10.0f * euler::constants <float>::two_pi));

    // Pan across texture, 45 texels a second across and 35 down at most; the texture repeats
    // every 256 texels, so the position wraps by that
    const euler::vec2 <float> heading{euler::cos(m_angle * 0.5f), euler::sin(m_angle * 0.7f)};
    m_centre_texel = euler::mod(m_centre_texel + euler::vec2 <float>{45.0f, 35.0f} * delta * heading, 256.0f);

    m_turn_speed = euler::clamp(
        m_turn_speed + 1.5f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), -8.0f, 8.0f);
    m_zoom = euler::clamp(m_zoom + 1.2f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 4.0f);

    if (in.pressed(neutrino::key::t)) {
        m_pattern = cycle(m_pattern, pattern::count);
        generate_texture(m_pattern);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void rotozoomer::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    const std::uint8_t* tex = m_texture.data();

    const float dyn_zoom = m_zoom * (1.2f + 0.5f * euler::sin(time() * 1.5f));
    const float inv_zoom = euler::rcp(dyn_zoom);

    // Screen offsets from the centre to texels: turned by the angle, shrunk by the zoom
    const euler::matrix <float, 3, 3> to_texels = euler::rotation_matrix2(m_angle) * inv_zoom;

    // The texels a pixel to the right is away
    const float du_x = to_texels(0, 0);
    const float dv_x = to_texels(1, 0);

    constexpr float half_w = static_cast <float>(w) * 0.5f;
    constexpr float half_h = static_cast <float>(h) * 0.5f;

    WITH_PIXELS(canvas(), px) {
        for (int y = 0; y < h; ++y) {
            const float dy = static_cast <float>(y) - half_h;
            const euler::vec3 <float> row_start = to_texels * euler::vec3 <float>{-half_w, dy, 0.0f};
            float u = m_centre_texel.x() + row_start.x();
            float v = m_centre_texel.y() + row_start.y();

            std::uint8_t* row = px.row(y).data();

            for (int x = 0; x < w; ++x) {
                const int iu = static_cast <int>(euler::floor(u)) & 255;
                const int iv = static_cast <int>(euler::floor(v)) & 255;

                row[x] = tex[(iv << 8) | iu];

                u += du_x;
                v += dv_x;
            }
        }
    }
}

std::unique_ptr <effect_base> make_rotozoomer() {
    return std::make_unique <rotozoomer>();
}

} // namespace demoscene
