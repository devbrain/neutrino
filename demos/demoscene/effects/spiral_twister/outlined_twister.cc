#include "spirals.hh"
#include "../../gallery/keys.hh"
#include "../../geometry/fixed16.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A twister drawn row by row: a square bar 90 pixels wide, each row's square turned and
 *        swayed by sines of the row and the time, its front faces shaded, outlined and shadowed.
 *
 * Row y turns the square by θ = 2π·sin(t + y/200)·cos(t/4) and centres it at 160 -
 * 45·sin(t/2 + y/200) + 45·cos(t + y/200). Corner i lies 45·cos(θ + iπ/2) from the centre, with a
 * shade of 45·(½ + ½·sin(θ + iπ/2)) entries into a ramp; the edge from corner i to corner i + 1
 * is a face seen from the front when it runs left to right, drawn as a span in its own ramp of 45
 * entries, red, green, magenta or blue, fading to black. Black lines 2 pixels wide mark the bar's
 * left and right edges and the fold between its faces, and a darker grey band 15 pixels wide to
 * its right is its shadow on the grey background. T turns through three styles: each face shaded
 * across from one corner's shade to the next's in 16.16 fixed point, each face one shade, its
 * right corner's, or each face flat in its ramp's first colour.
 *
 * Port notes: twister by Pierre-Jean Turpeau (oldskewlish). Its maths is C's, floats with the
 * sines in doubles; a negative step of shade is shifted as x86 shifts it.
 */
class outlined_twister final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    outlined_twister();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "θ(y) = 2π·sin(t + y/200)·cos(t/4), xᵢ = x₀(y) + 45·cos(θ + iπ/2), shade = 45·(½ + ½·sin(θ + iπ/2))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "twister: a twisting bar with shaded faces, a black outline and a drop shadow.";
    }

private:
    static constexpr int half_width = 45;
    static constexpr int gradient_size = half_width;
    static constexpr int gradient_first_index = 3;
    static constexpr int outline_size = 2;
    static constexpr int shadow_size = 15;

    struct vertex {
        float x = 0;
        float y = 0;
        std::uint8_t color = 0;
    };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void draw_face_row(const vertex& v1, const vertex& v2, int y);
    void line(int x, int y, int len, std::uint8_t color);

    enum class shading { gradient, right_corner, flat, count };
    shading m_style = shading::gradient;
};

outlined_twister::outlined_twister()
    : screen_effect(mode_13h_framework, frame_start::clear) {
    screen().set_palette_color(0, neutrino::color(0x88, 0x88, 0x88));                 // background
    screen().set_palette_color(1, neutrino::color(0x66, 0x66, 0x66));                 // shadow
    screen().set_palette_color(2, neutrino::color(0x00, 0x00, 0x00));                        // outline
    constexpr std::array <std::uint32_t, 4> colors{0xFF0000, 0x00FF00, 0xFF00FF, 0x0000FF};
    for (int i = 0; i < 4; ++i) {
        const int first = gradient_first_index + gradient_size * i;
        const int last = gradient_first_index + gradient_size * (i + 1) - 1;
        screen().set_palette(first, linear_gradient(first, colors[static_cast <std::size_t>(i)], last, 0));
    }
}

void outlined_twister::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        m_style = cycle(m_style, shading::count);
    }
}

// DrawHorizontalLine: the sample keeps its lines on the screen.
void outlined_twister::line(int x, int y, int len, std::uint8_t color) {
    if (len <= 0) {
        return;
    }
    const auto pixels = screen().pixels();
    std::fill_n(pixels.begin() + y * width + x, len, color);
}

void outlined_twister::draw_face_row(const vertex& v1, const vertex& v2, int y) {
    switch (m_style) {
    case shading::right_corner:
        line(static_cast <int>(v1.x), y, static_cast <int>(v2.x - v1.x),
             static_cast <std::uint8_t>(static_cast <float>(v1.color) + gradient_size * v2.y));
        break;
    case shading::flat:
        line(static_cast <int>(v1.x), y, static_cast <int>(v2.x - v1.x), v1.color);
        break;
    default: {
        const auto dx = static_cast <int>(v2.x - v1.x);
        if (dx == 0) {
            return;
        }
        const fixed16 delta_lum = fixed16::of(x86_int(gradient_size * v2.y - gradient_size * v1.y)) / dx;
        fixed16 color = fixed16::of(x86_int(static_cast <float>(v1.color) + gradient_size * v1.y));
        const auto pixels = screen().pixels();
        for (int i = 0; i < dx; ++i, color += delta_lum) {
            const auto x = static_cast <int>(v1.x + static_cast <float>(i));
            pixels[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color.floor());
        }
        break;
    }
    }
}

void outlined_twister::frame() {
    const std::uint32_t milliseconds = milliseconds_since_start(time());
    const auto elapsed_time = static_cast <float>(static_cast <double>(static_cast <float>(milliseconds)) * 0.002);
    std::array <vertex, 4> v{};
    for (int i = 0; i < 4; ++i) {
        v[static_cast <std::size_t>(i)].color = static_cast <std::uint8_t>(gradient_first_index + gradient_size * i);
    }
    constexpr int center_x = width >> 1;
    const float height_inv = 1.0f / height;
    for (int y = 0; y < height; ++y) {
        const float vertical_step = static_cast <float>(y) * height_inv;
        const auto x_position = static_cast <int>(
            center_x - half_width * std::sin(static_cast <double>(elapsed_time * 0.5f + vertical_step)) +
            half_width * std::cos(static_cast <double>(elapsed_time + vertical_step)));
        const auto torsion_angle = static_cast <float>(euler::constants <double>::two_pi *
                                                       std::sin(static_cast <double>(elapsed_time + vertical_step)) *
                                                       std::cos(static_cast <double>(elapsed_time * 0.25f)));
        for (int i = 0; i < 4; ++i) {
            vertex& p = v[static_cast <std::size_t>(i)];
            const double angle = static_cast <double>(torsion_angle) + i * euler::constants <double>::half_pi;
            p.x = static_cast <float>(std::cos(angle));
            p.y = static_cast <float>(0.5 + 0.5 * std::sin(angle));
        }
        for (vertex& p : v) {
            p.x *= half_width;
            p.x += static_cast <float>(x_position);
        }
        int outline_left = width;
        int outline_right = 0;
        int outline_middle = 0;               // always set: the bar is on the screen
        for (std::size_t i = 0; i < 4; ++i) {
            const vertex& a = v[i];
            const vertex& b = v[(i + 1) & 3];
            if (a.x < b.x) {
                draw_face_row(a, b, y);
                if (b.x > static_cast <float>(outline_right)) {
                    outline_right = static_cast <int>(b.x);
                    outline_middle = static_cast <int>(a.x);
                }
                if (a.x < static_cast <float>(outline_left)) {
                    outline_left = static_cast <int>(a.x);
                }
            }
        }
        line(outline_left - outline_size, y, outline_size, 2);
        line(outline_right - 1, y, outline_size, 2);
        line(outline_middle - outline_size / 2, y, outline_size, 2);
        line(outline_right - 1 + outline_size, y, shadow_size, 1);
    }
}

} // namespace

std::unique_ptr <effect_base> make_outlined_twister() {
    return std::make_unique <outlined_twister>();
}

} // namespace demoscene
