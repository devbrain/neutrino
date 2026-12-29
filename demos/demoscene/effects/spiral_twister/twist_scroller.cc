#include "spirals.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief twister2 by Johan Gardhage (retro-demoeffects): a square bar twisting along the
 *        screen, each column turned by sines of its position and the time, with a line of
 *        text scrolling round its faces, each face shaded by its depth.
 *
 * The program wraps a picture of text, 320x32, round the bar. Here the text is drawn in the
 * VGA's 8x16 font, each row twice, in colour 64 where the picture's letters had it, and the
 * palette is the program's: 0 to 63 purple, 64 to 127 cyan; it never shows the rest, black.
 * Its angles go through an unsigned int; a negative one there is what its x86 build gives:
 * the remainder of its truncated value, as two's complement, by 256.
 */
class twist_scroller final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    twist_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "a(x) = 100·cos(t) + 80·sin(x/4 + 2t)·cos(sin t), c = 1260 / (60 - z)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "twister2.cpp: a line of text scrolling round a twisting bar, each face shaded by its depth.";
    }

private:
    struct vertex {
        int y = 0;
        int z = 0;
    };

    static constexpr int rad = 40;
    static constexpr int zrate = 20;
    static constexpr int image_width = 320;
    static constexpr int image_height = 32;
    static constexpr std::string_view text = "* Words wound round a twisting bar ... *";
    static constexpr std::array <std::array <std::size_t, 3>, 8> visible{{
        {3, 0, 1}, {2, 3, 0}, {2, 3, 0}, {1, 2, 3}, {1, 2, 3}, {0, 1, 2}, {0, 1, 2}, {3, 0, 1}}};

    void frame() override;

    std::vector <std::uint8_t> m_image = std::vector <std::uint8_t>(image_width * image_height);
    std::array <vertex, 4> m_vertex{};
    int m_amul = 0;
};

// SIN and COS: an angle of 256 steps a turn
[[nodiscard]] double retro_sin(double x) {
    return std::sin(x * 2.0 * std::numbers::pi / 256);
}

[[nodiscard]] double retro_cos(double x) {
    return std::cos(x * 2.0 * std::numbers::pi / 256);
}

twist_scroller::twist_scroller()
    : screen_effect(retro_320x240, frame_start::clear) {
    static_assert(text.size() * 8 == image_width);
    const std::vector <std::uint8_t> font = rom_font(text_mode::vga_80x25);
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[i])) * 16;
        for (int row = 0; row < image_height; ++row) {
            for (int column = 0; column < 8; ++column) {
                if (((font[glyph + static_cast <std::size_t>(row / 2)] << column) & 0x80) != 0) {
                    const std::size_t at = static_cast <std::size_t>(row * image_width) + i * 8 +
                                           static_cast <std::size_t>(column);
                    m_image[at] = 64;
                }
            }
        }
    }
    for (int i = 0; i < 64; ++i) {
        const auto v = static_cast <std::uint8_t>(i);
        screen().set_palette_color(i, neutrino::color(v, 0, v));
        screen().set_palette_color(64 + i, neutrino::color(0,
                                                           static_cast <std::uint8_t>(64 + i),
                                                           static_cast <std::uint8_t>(64 + i)));
    }
}

void twist_scroller::frame() {
    const auto pixels = screen().pixels();
    ++m_amul;
    for (int x = 0; x < width; ++x) {
        const double turn = 100 * retro_cos(m_amul) + 80 * retro_sin(x / 4 + m_amul * 2) * retro_cos(retro_sin(m_amul));
        const auto angle = static_cast <int>(static_cast <unsigned>(static_cast <long long>(turn)) % 256u);
        const auto& face = visible[static_cast <std::size_t>(angle / image_height)];
        for (const std::size_t v : face) {
            const int at = angle + static_cast <int>(v) * 64;
            m_vertex[v].y = static_cast <int>(rad * retro_sin(at));
            m_vertex[v].z = static_cast <int>(rad * retro_cos(at));
        }
        const vertex& v0 = m_vertex[face[0]];
        const vertex& v1 = m_vertex[face[1]];
        const vertex& v2 = m_vertex[face[2]];
        float c0 = static_cast <float>((zrate * 63) / (rad - v0.z + zrate));
        float c1 = static_cast <float>((zrate * 63) / (rad - v1.z + zrate));
        const auto c2 = static_cast <float>((zrate * 63) / (rad - v2.z + zrate));
        float dm0 = 0;
        float dc0 = 0;
        const auto dh0 = static_cast <float>(v1.y - v0.y);
        if (dh0 != 0) {
            dm0 = image_height / dh0;
            dc0 = (c1 - c0) / dh0;
        }
        float dm1 = 0;
        float dc1 = 0;
        const auto dh1 = static_cast <float>(v2.y - v1.y);
        if (dh1 != 0) {
            dm1 = image_height / dh1;
            dc1 = (c2 - c1) / dh1;
        }
        const auto om = static_cast <float>((x + m_amul * 2) % image_width);
        float pm0 = 0;
        float pm1 = 0;
        int y = 159 + v0.y;
        auto py = static_cast <float>(v0.y);
        const auto put = [&](float pm, float c) {
            const std::uint8_t color = m_image[static_cast <std::size_t>(static_cast <int>(pm) * image_width +
                                                                         static_cast <int>(om))];
            pixels[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(c + color);
        };
        for (; py < static_cast <float>(v1.y); ++py) {
            put(pm0, c0);
            c0 += dc0;
            pm0 += dm0;
            ++y;
        }
        for (; py < static_cast <float>(v2.y); ++py) {
            put(pm1, c1);
            c1 += dc1;
            pm1 += dm1;
            ++y;
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_twist_scroller() {
    return std::make_unique <twist_scroller>();
}

} // namespace demoscene
