#include "texture_cubes.hh"
#include "cube3_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../raster/lines.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A turning cube whose faces are mapped with a texture that a scroll text moves across.
 *
 * The text is a bitmap of 77 by 5 characters, each '#' a shaded 5x5 square, so 385 by 25 pixels.
 * A frame copies 256 of its columns, from the scroll position on round its width and flipped
 * upside down, to rows 120 to 144 of the 256x256 texture, and draws a frame two pixels wide round
 * the texture's edges; the scroll position moves on by 100 pixels a second. Then the cube of
 * twelve triangles, two a face and each face the whole texture, turns on by 2 radians a second
 * about x, y and z, is projected, and the triangles that face the viewer are texture-mapped far to
 * near onto a cleared screen. The palette is a ramp of grey.
 *
 * Port notes: scrollercube.cpp by Johan Gardhage (retro-demoeffects), on his RETRO library. The
 * frame's lines are clipped to the library's screen height, 240, as the program's call left the
 * height as it was: the frame has no bottom edge, and its sides stop 16 rows short.
 */
class scroll_textured_cube final : public screen_effect {
public:
    scroll_textured_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "texture rows 120..144 ← bitmap[24 - y][(frame + x) mod 385], frame += 100/s";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "scrollercube.cpp: a cube turning, its faces mapped with a scroll text moving across them.";
    }

private:
    static constexpr int text_height = 5;
    static constexpr int text_width = 77;
    static constexpr int font_height = 5;
    static constexpr int font_width = 5;
    static constexpr int image_height = 256;
    static constexpr int image_width = 256;
    static constexpr int bitmap_height = font_height * text_height;
    static constexpr int bitmap_width = font_width * text_width;

    void frame() override;

    std::array <std::uint8_t, image_width * image_height> m_image{};
    std::array <std::array <std::uint8_t, bitmap_width>, bitmap_height> m_bitmap{};
    obj_model m_model = obj_model::load(assets::cube3_obj_data());
    float m_scroll = 0;
    radian_angles m_angles;
};

scroll_textured_cube::scroll_textured_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    static constexpr std::array <std::array <int, font_width>, font_height> font{{
        {10, 30, 30, 30, 10},
        {30, 90, 70, 50, 30},
        {30, 70, 70, 50, 30},
        {30, 50, 50, 50, 30},
        {10, 30, 30, 30, 10}}};
    static constexpr std::array <std::string_view, text_height> text{
        "                            ##  ## ##   #  #   #    ### ### # # ###         ",
        "                           #   #   # # # # #   #     #  #   # #  #          ",
        "                            #  #   ##  # # #   #     #  ##   #   #          ",
        "                             # #   # # # # #   #     #  #   # #  #          ",
        "                           ##   ## # #  #  ### ###   #  ### # #  #          "};
    screen().set_palette(grey_palette());
    for (std::size_t text_row = 0; text_row < text_height; ++text_row) {
        for (std::size_t text_column = 0; text_column < text[text_row].size(); ++text_column) {
            if (text[text_row][text_column] == '#') {
                for (std::size_t font_y = 0; font_y < font_height; ++font_y) {
                    for (std::size_t font_x = 0; font_x < font_width; ++font_x) {
                        m_bitmap[text_row * font_height + font_y][text_column * font_width + font_x] =
                            static_cast <std::uint8_t>(font[font_y][font_x]);
                    }
                }
            }
        }
    }
}

void scroll_textured_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_scroll = static_cast <float>(static_cast <double>(m_scroll) + seconds * 100);
    // Move scroller
    for (int x = 0; x < image_width; ++x) {
        const int bitmap_column = static_cast <int>(m_scroll + static_cast <float>(x)) % bitmap_width;
        for (int y = 0; y < bitmap_height; ++y) {
            const int bitmap_row = bitmap_height - (y + 1);
            m_image[static_cast <std::size_t>((120 + y) * image_width + x)] =
                m_bitmap[static_cast <std::size_t>(bitmap_row)][static_cast <std::size_t>(bitmap_column)];
        }
    }
    // Draw square, then the second one inside it
    const auto line = [this](int x1, int y1, int x2, int y2) {
        draw_line(m_image, x1, y1, x2, y2, 60, image_width);
    };
    for (int edge = 0; edge < 2; ++edge) {
        line(0, edge, image_width - 1, edge);
        line(0, image_height - 1 - edge, image_width - 1, image_height - 1 - edge);
        line(edge, 0, edge, image_height - 1);
        line(image_width - 1 - edge, 0, image_width - 1 - edge, image_height - 1);
    }
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_texture(screen().pixels(), m_image);
}

} // namespace

std::unique_ptr <effect_base> make_scroll_textured_cube() {
    return std::make_unique <scroll_textured_cube>();
}

} // namespace demoscene
