#include "../gallery/effect_base.hh"
#include "../gallery/effects.hh"
#include "../geometry/fixed16.hh"
#include "../runtime/x86_conversion.hh"
#include "../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace demoscene {

namespace {

constexpr int texture_size = 256;           // the rotozoom's texture, square

/**
 * @brief Parallax checkerboards: four boards, each half the squares' size of the one before and
 *        moving at half its speed, each pixel the colour of the nearest board lit there.
 *
 * Board k has squares of 120·2⁻ᵏ pixels and is moved by 2⁻ᵏ of (320 + 320·sin t, 200 +
 * 200·sin(t/2)), so the smaller boards move slower and look farther away. A pixel is lit on a
 * board where its column's square and its row's square differ in parity; it takes colour k + 1
 * of the first board lit there, else black, so the front board hides the ones behind it. The
 * colours run from a light pink in front to a dark purple at the back. The second mode pushes
 * each row sideways by 20 + 20·sin(t + 0.05·row). The third is a rotozoom: four layers of a
 * 256x256 texture, a 2x2 checker, walked across the screen in 16.16 fixed-point steps turned by
 * the angle t and scaled by 1.75 + cos(0.75t) - 0.5·sin(1.25t), each layer's steps 1.5 times the
 * one before so its squares come smaller; the first lit layer gives the colour again.
 *
 * Port notes: checkbrd by Pierre-Jean Turpeau (oldskewlish). The rotozoom's layers all start at
 * the same texture point on the top-left pixel, so they zoom about that corner, and their 16.16
 * positions wrap as the sample's ints do on x86. Space turns through the three modes, as in the
 * sample.
 */
class checkerboards_effect final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    checkerboards_effect();

private:
    enum class mode {
        layers,
        row_sines,
        rotozoom
    };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void draw_layers(float elapsed_time);
    void draw_rotozoom(float elapsed_time);

    static constexpr int layers = 4;
    mode m_mode = mode::layers;
};

/// The sample's map at column @p x of row @p row, as InitMap() fills it: dark below x = row,
/// then runs of row + 1 pixels lit and dark by turns.
bool map_lit(int x, int row) {
    return ((x + 1) / (row + 1)) % 2 == 1;
}

/// The rotozoom's texture: a 2x2 checker of 128-pixel squares, the top left lit.
bool texture_lit(int x, int y) {
    return (y < texture_size / 2) == (x < texture_size / 2);
}

checkerboards_effect::checkerboards_effect()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    screen().set_palette_color(0, neutrino::color(0x00, 0x00, 0x00));
    screen().set_palette_color(1, neutrino::color(0xff, 0xb2, 0xa7));
    screen().set_palette_color(2, neutrino::color(0xe6, 0x73, 0x9f));
    screen().set_palette_color(3, neutrino::color(0xcc, 0x0e, 0x74));
    screen().set_palette_color(4, neutrino::color(0x79, 0x0c, 0x5a));
}

void checkerboards_effect::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_mode = m_mode == mode::layers ? mode::row_sines : m_mode == mode::row_sines ? mode::rotozoom : mode::layers;
    }
}

void checkerboards_effect::frame() {
    const float elapsed_time = static_cast <float>(milliseconds_since_start(time())) * 0.001f;
    if (m_mode == mode::rotozoom) {
        draw_rotozoom(elapsed_time);
    } else {
        draw_layers(elapsed_time);
    }
}

void checkerboards_effect::draw_layers(float elapsed_time) {
    std::array <int, layers> pos_x{};
    std::array <int, layers> pos_y{};
    std::array <int, layers> map_index{};
    std::array <int, layers> pattern_size{};
    const auto x = static_cast <int>(width + width * std::sin(static_cast <double>(elapsed_time)));
    const auto y = static_cast <int>(height + height * std::sin(static_cast <double>(elapsed_time * .5f)));
    for (int i = 0; i < layers; ++i) {
        const auto zoom_factor = static_cast <float>(std::pow(static_cast <double>(.5f), i));
        const auto k = static_cast <std::size_t>(i);
        pos_x[k] = static_cast <int>(static_cast <float>(x) * zoom_factor);
        pos_y[k] = static_cast <int>(static_cast <float>(y) * zoom_factor);
        map_index[k] = static_cast <int>(120 * zoom_factor);
        pattern_size[k] = map_index[k] * 2;
    }
    const auto pixels = screen().pixels();
    for (int j = 0; j < height; ++j) {
        int dx = 0;
        if (m_mode == mode::row_sines) {
            const float phase = elapsed_time + static_cast <float>(j) * 0.05f;
            dx = static_cast <int>(20 + 20 * std::sin(static_cast <double>(phase)));
        }
        std::array <bool, layers> invert{};
        for (std::size_t k = 0; k < layers; ++k) {
            invert[k] = ((j + pos_y[k]) / map_index[k]) % 2 == 1;
        }
        for (int i = 0; i < width; ++i) {
            std::uint8_t color = 0;
            for (std::size_t k = 0; k < layers; ++k) {
                const bool lit = map_lit((i + pos_x[k] + dx) % pattern_size[k], map_index[k]) != invert[k];
                if (lit) {
                    color = static_cast <std::uint8_t>(k + 1);
                    break;
                }
            }
            pixels[static_cast <std::size_t>(j * width + i)] = color;
        }
    }
}

void checkerboards_effect::draw_rotozoom(float elapsed_time) {
    // UpdateRotaryCheckerBoard
    const float angle = elapsed_time;
    const double a = static_cast <double>(angle);
    const auto scale_factor = static_cast <float>(1.75 + std::cos(a * 0.75) - 0.5 * std::sin(a * 1.25));
    const auto position_x = static_cast <int>((texture_size >> 1) * std::cos(a * 0.75));
    const auto position_y = static_cast <int>((texture_size >> 1) * std::sin(a * 2));

    // DrawRotaryCheckerBoard
    const float scale = static_cast <float>(1 << 16) * scale_factor;
    const double s = static_cast <double>(scale);
    const euler::vec2d from_centre(position_x - (width >> 1), position_y - (height >> 1));
    const auto start_u = static_cast <float>(s * euler::dot(from_centre, euler::vec2d(std::cos(a), std::sin(a))));
    const auto start_v = static_cast <float>(-s * euler::dot(from_centre, euler::vec2d(std::sin(a), std::cos(a))));
    const auto du_dx = static_cast <float>(static_cast <double>(scale * width) * std::cos(a) / width);
    const auto dv_dx = static_cast <float>(static_cast <double>(-scale * width) * std::sin(a) / width);
    const auto du_dy = static_cast <float>(static_cast <double>(scale * height) * std::sin(a) / height);
    const auto dv_dy = static_cast <float>(static_cast <double>(scale * height) * std::cos(a) / height);

    // The layers' texture positions and steps in 16.16, wrapping as the sample's ints do on x86.
    std::array <fixed16, layers> row_u{};
    std::array <fixed16, layers> row_v{};
    std::array <fixed16, layers> right_u{};
    std::array <fixed16, layers> right_v{};
    std::array <fixed16, layers> down_u{};
    std::array <fixed16, layers> down_v{};
    const auto bits = [](float v) { return fixed16::from_bits(x86_int(v)); };
    float zoom_factor = 1.f;
    for (std::size_t k = 0; k < layers; ++k) {
        row_u[k] = bits(start_u);
        row_v[k] = bits(start_v);
        right_u[k] = bits(zoom_factor * du_dx);
        right_v[k] = bits(zoom_factor * dv_dx);
        down_u[k] = bits(zoom_factor * du_dy);
        down_v[k] = bits(zoom_factor * dv_dy);
        zoom_factor *= 1.5f;
    }
    const auto pixels = screen().pixels();
    std::size_t to = 0;
    for (int j = 0; j < height; ++j) {
        std::array <fixed16, layers> u = row_u;
        std::array <fixed16, layers> v = row_v;
        for (int i = 0; i < width; ++i) {
            std::uint8_t c = 0;
            for (std::size_t k = 0; k < layers; ++k) {
                if (texture_lit(u[k].floor() & 0xFF, v[k].floor() & 0xFF)) {
                    c = static_cast <std::uint8_t>(k + 1);
                    break;
                }
            }
            pixels[to++] = c;
            for (std::size_t k = 0; k < layers; ++k) {
                u[k] += right_u[k];
                v[k] += right_v[k];
            }
        }
        for (std::size_t k = 0; k < layers; ++k) {
            row_u[k] += down_u[k];
            row_v[k] += down_v[k];
        }
    }
}

const registration card{{
    .number = 56,
    .name = "Layered Checkerboards",
    .summary = "Checkerboards in parallax and waves",
    .original_file = "checkbrd (oldskewlish)",
    .author = "Pierre-Jean Turpeau",
    .math_formula = "c = 1 + min{k : floor((x + 2⁻ᵏp)/sₖ) + floor((y + 2⁻ᵏq)/sₖ) odd}, sₖ = 120·2⁻ᵏ",
    .description = "Four checkerboards in parallax, each half the size and speed of the one in front; then each row "
                   "pushed by a sine, then four rotozoomed checkers.",
    .controls_hint = "Space: Next Mode",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <checkerboards_effect>();
    }}};

} // namespace

} // namespace demoscene
