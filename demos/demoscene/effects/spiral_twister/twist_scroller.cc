#include "spirals.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/rom_glyphs.hh"

#include <euler/core/types.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A twister: a square bar along the screen, each column turned by its own angle, with a
 *        line of text wrapped round its faces and each face shaded by its depth.
 *
 * Column x turns the bar's square cross-section by a(x) = 100·cos t + 80·sin(x/4 + 2t)·cos(sin t),
 * in 256ths of a turn, t counting the frames, so the twist travels along the bar. The angle picks,
 * from a table of eight, the three corners of the two faces that show; each corner's y and z are
 * the sine and cosine of the angle plus its quarter turns, at radius 40. Each face is a vertical
 * span from one corner's y to the next's, its shade 1260 / (60 - z) interpolated between the
 * corners' and its picture row stepped so the picture's 32 rows fill the face. The picture is a
 * line of text, 320 by 32, read at column (x + 2t) mod 320, so the text scrolls round the bar; a
 * pixel is the shade plus the picture's 0 or 64, a purple ramp outside the letters and a cyan one
 * in them.
 *
 * Port notes: twister2 by Johan Gardhage (retro-demoeffects). The program's picture of text is
 * drawn here in the VGA's 8x16 font, each row twice, in colour 64; the palette is the program's,
 * 0 to 63 purple, 64 to 127 cyan, and the rest black, never shown. A negative angle goes through
 * an unsigned int as the program's x86 build did: the remainder of its truncated value, as two's
 * complement, by 256.
 */
class twist_scroller final : public screen_effect {
    static constexpr int width = window_320x240.size.width;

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

    static constexpr int radius = 40;
    static constexpr int eye_gap = 20;          // the eye's distance from the bar's edge, for the shade
    static constexpr int image_width = 320;
    static constexpr int image_height = 32;
    static constexpr std::string_view text = "* Words wound round a twisting bar ... *";
    static constexpr std::array <std::array <std::size_t, 3>, 8> visible{{
        {3, 0, 1}, {2, 3, 0}, {2, 3, 0}, {1, 2, 3}, {1, 2, 3}, {0, 1, 2}, {0, 1, 2}, {3, 0, 1}}};

    void frame() override;

    std::vector <std::uint8_t> m_image = std::vector <std::uint8_t>(image_width * image_height);
    std::array <vertex, 4> m_corners{};
    int m_step = 0;
};

// SIN and COS: an angle of 256 steps a turn
[[nodiscard]] double sine_256ths(double x) {
    return std::sin(x * euler::constants <double>::two_pi / 256);
}

[[nodiscard]] double cosine_256ths(double x) {
    return std::cos(x * euler::constants <double>::two_pi / 256);
}

twist_scroller::twist_scroller()
    : screen_effect(window_320x240, frame_start::clear) {
    static_assert(text.size() * 8 == image_width);
    // the 8x16 font, each pixel two rows tall
    static_assert(image_height == 2 * 16);
    for_each_text_pixel(rom_glyphs::of(neutrino::bios_font::vga_8x16), text, {0, 0}, [&](int x, int y) {
        m_image[static_cast <std::size_t>(2 * y * image_width + x)] = 64;
        m_image[static_cast <std::size_t>((2 * y + 1) * image_width + x)] = 64;
    });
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
    ++m_step;
    for (int x = 0; x < width; ++x) {
        const double turn =
            100 * cosine_256ths(m_step) + 80 * sine_256ths(x / 4 + m_step * 2) * cosine_256ths(sine_256ths(m_step));
        const auto angle = static_cast <int>(x86_unsigned(turn) % 256u);
        const auto& face = visible[static_cast <std::size_t>(angle / image_height)];
        for (const std::size_t v : face) {
            const int at = angle + static_cast <int>(v) * 64;
            m_corners[v].y = static_cast <int>(radius * sine_256ths(at));
            m_corners[v].z = static_cast <int>(radius * cosine_256ths(at));
        }
        const vertex& v0 = m_corners[face[0]];
        const vertex& v1 = m_corners[face[1]];
        const vertex& v2 = m_corners[face[2]];
        float upper_shade = static_cast <float>((eye_gap * 63) / (radius - v0.z + eye_gap));
        float lower_shade = static_cast <float>((eye_gap * 63) / (radius - v1.z + eye_gap));
        const auto end_shade = static_cast <float>((eye_gap * 63) / (radius - v2.z + eye_gap));
        float upper_row_step = 0;
        float upper_shade_step = 0;
        const auto upper_height = static_cast <float>(v1.y - v0.y);
        if (upper_height != 0) {
            upper_row_step = image_height / upper_height;
            upper_shade_step = (lower_shade - upper_shade) / upper_height;
        }
        float lower_row_step = 0;
        float lower_shade_step = 0;
        const auto lower_height = static_cast <float>(v2.y - v1.y);
        if (lower_height != 0) {
            lower_row_step = image_height / lower_height;
            lower_shade_step = (end_shade - lower_shade) / lower_height;
        }
        const auto picture_column = static_cast <float>((x + m_step * 2) % image_width);
        float upper_row = 0;
        float lower_row = 0;
        int y = 159 + v0.y;
        auto face_y = static_cast <float>(v0.y);
        const auto put = [&](float picture_row, float shade) {
            const std::uint8_t color = m_image[static_cast <std::size_t>(static_cast <int>(picture_row) * image_width +
                                                                         static_cast <int>(picture_column))];
            pixels[static_cast <std::size_t>(y * width + x)] = static_cast <std::uint8_t>(shade + color);
        };
        for (; face_y < static_cast <float>(v1.y); ++face_y) {
            put(upper_row, upper_shade);
            upper_shade += upper_shade_step;
            upper_row += upper_row_step;
            ++y;
        }
        for (; face_y < static_cast <float>(v2.y); ++face_y) {
            put(lower_row, lower_shade);
            lower_shade += lower_shade_step;
            lower_row += lower_row_step;
            ++y;
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_twist_scroller() {
    return std::make_unique <twist_scroller>();
}

} // namespace demoscene
