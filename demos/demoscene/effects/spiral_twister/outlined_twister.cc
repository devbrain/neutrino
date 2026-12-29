#include "spirals.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief twister by Pierre-Jean Turpeau (oldskewlish): a square bar 90 pixels wide twisting
 *        down the screen, its visible faces in red, green, magenta and blue ramps, with a black
 *        outline at its edges and its middle and a drop shadow on its right.
 *
 * Each row turns the square by 2π·sin(t + y/200)·cos(t/4) and sways it by two sines. T turns
 * through the sample's three styles: each face shaded across from edge to edge in 16.16 fixed
 * point; one shade a face by how bright its far edge is; and the face's own colour. Its maths is
 * C's, floats with the sines in doubles; a negative step of shade is shifted as x86 shifts it.
 */
class outlined_twister final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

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

    int m_rendering_type = 0;
};

outlined_twister::outlined_twister()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    screen().set_palette_color(0, neutrino::color(0x88, 0x88, 0x88));                 // background
    screen().set_palette_color(1, neutrino::color(0x66, 0x66, 0x66));                 // shadow
    screen().set_palette_color(2, neutrino::color(0x00, 0x00, 0x00));                        // outline
    constexpr std::array <std::uint32_t, 4> colors{0xFF0000, 0x00FF00, 0xFF00FF, 0x0000FF};
    for (int i = 0; i < 4; ++i) {
        const int i1 = gradient_first_index + gradient_size * i;
        const int i2 = gradient_first_index + gradient_size * (i + 1) - 1;
        const auto ramp = oldskewlish_gfx::linear_gradient(i1, colors[static_cast <std::size_t>(i)], i2, 0);
        for (std::size_t k = 0; k < ramp.size(); ++k) {
            screen().set_palette_color(i1 + static_cast <int>(k), oldskewlish_gfx::to_color(ramp[k]));
        }
    }
}

void outlined_twister::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        m_rendering_type = (m_rendering_type + 1) % 3;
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
    switch (m_rendering_type) {
    case 1:
        line(static_cast <int>(v1.x), y, static_cast <int>(v2.x - v1.x),
             static_cast <std::uint8_t>(static_cast <float>(v1.color) + gradient_size * v2.y));
        break;
    case 2:
        line(static_cast <int>(v1.x), y, static_cast <int>(v2.x - v1.x), v1.color);
        break;
    default: {
        const auto dx = static_cast <int>(v2.x - v1.x);
        if (dx == 0) {
            return;
        }
        int delta_lum = static_cast <int>(gradient_size * v2.y - gradient_size * v1.y);
        delta_lum = static_cast <int>(static_cast <unsigned>(delta_lum) << 16);
        delta_lum /= dx;
        int color = static_cast <int>(static_cast <float>(v1.color) + gradient_size * v1.y) << 16;
        const auto pixels = screen().pixels();
        for (int i = 0; i < dx; ++i, color += delta_lum) {
            const auto x = static_cast <int>(v1.x + static_cast <float>(i));
            pixels[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(color >> 16);
        }
        break;
    }
    }
}

void outlined_twister::frame() {
    const auto pixels = screen().pixels();
    std::ranges::fill(pixels, std::uint8_t{0});
    const std::uint32_t milliseconds = oldskewlish_milliseconds(time());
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
        const auto torsion_angle = static_cast <float>(2 * std::numbers::pi *
                                                       std::sin(static_cast <double>(elapsed_time + vertical_step)) *
                                                       std::cos(static_cast <double>(elapsed_time * 0.25f)));
        for (int i = 0; i < 4; ++i) {
            vertex& p = v[static_cast <std::size_t>(i)];
            const double angle = static_cast <double>(torsion_angle) + i * (std::numbers::pi / 2);
            p.x = static_cast <float>(std::cos(angle));
            p.y = static_cast <float>(0.5 + 0.5 * std::sin(angle));
        }
        for (vertex& p : v) {
            p.x *= half_width;
            p.x += static_cast <float>(x_position);
        }
        int outline_xmin = width;
        int outline_xmax = 0;
        int outline_xmed = 0;               // always set: the bar is on the screen
        for (std::size_t i = 0; i < 4; ++i) {
            const vertex& a = v[i];
            const vertex& b = v[(i + 1) & 3];
            if (a.x < b.x) {
                draw_face_row(a, b, y);
                if (b.x > static_cast <float>(outline_xmax)) {
                    outline_xmax = static_cast <int>(b.x);
                    outline_xmed = static_cast <int>(a.x);
                }
                if (a.x < static_cast <float>(outline_xmin)) {
                    outline_xmin = static_cast <int>(a.x);
                }
            }
        }
        line(outline_xmin - outline_size, y, outline_size, 2);
        line(outline_xmax - 1, y, outline_size, 2);
        line(outline_xmed - outline_size / 2, y, outline_size, 2);
        line(outline_xmax - 1 + outline_size, y, shadow_size, 1);
    }
}

} // namespace

std::unique_ptr <effect_base> make_outlined_twister() {
    return std::make_unique <outlined_twister>();
}

} // namespace demoscene
