#include "texture_cubes.hh"
#include "../../retro_assets.hh"
#include "../../retro_gfx.hh"
#include "../../retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief scrollercube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three
 *        axes, its faces mapped with a texture in which the words "scroll text" scroll by in
 *        blocks of a shaded 5x5 square, inside a frame two pixels wide.
 *
 * Each frame the scroller moves on by 100 pixels a second: 256 columns of its 385-wide bitmap,
 * flipped upside down, are copied to rows 120 to 144 of the 256x256 texture, and the frame's
 * lines are drawn round its edges. The lines are clipped to the library's screen height, 240,
 * as its call leaves the height as it is: they stop short of the texture's last 16 rows. Then
 * the RETRO model -- the cube of twelve triangles, each with half the texture -- turns on by 2
 * radians a second about x, y and z, is projected, and its faces towards the viewer are mapped
 * far to near on a screen cleared each frame. The palette is a ramp of grey.
 */
class scrollercube final : public screen_effect {
public:
    scrollercube();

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
    retro_model m_model = retro_model::load(retro_assets::cube3_obj);
    float m_frame = 0;
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

scrollercube::scrollercube()
    : screen_effect(retro_320x240, frame_start::clear) {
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
    for (int i = 0; i < 256; ++i) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(i),
                                                      static_cast <std::uint8_t>(i),
                                                      static_cast <std::uint8_t>(i)));
    }
    for (std::size_t ty = 0; ty < text_height; ++ty) {
        for (std::size_t tx = 0; tx < text[ty].size(); ++tx) {
            if (text[ty][tx] == '#') {
                for (std::size_t fy = 0; fy < font_height; ++fy) {
                    for (std::size_t fx = 0; fx < font_width; ++fx) {
                        m_bitmap[ty * font_height + fy][tx * font_width + fx] =
                            static_cast <std::uint8_t>(font[fy][fx]);
                    }
                }
            }
        }
    }
}

void scrollercube::frame() {
    const double deltatime = retro_deltatime(time());
    m_frame = static_cast <float>(static_cast <double>(m_frame) + deltatime * 100);
    // Move scroller
    for (int x = 0; x < image_width; ++x) {
        const int xsrc = static_cast <int>(m_frame + static_cast <float>(x)) % bitmap_width;
        for (int y = 0; y < bitmap_height; ++y) {
            const int ysrc = bitmap_height - (y + 1);
            m_image[static_cast <std::size_t>((120 + y) * image_width + x)] =
                m_bitmap[static_cast <std::size_t>(ysrc)][static_cast <std::size_t>(xsrc)];
        }
    }
    // Draw square, then the second one inside it
    const auto line = [this](int x1, int y1, int x2, int y2) {
        retro_gfx::draw_line(m_image, x1, y1, x2, y2, 60, image_width);
    };
    for (int edge = 0; edge < 2; ++edge) {
        line(0, edge, image_width - 1, edge);
        line(0, image_height - 1 - edge, image_width - 1, image_height - 1 - edge);
        line(edge, 0, edge, image_height - 1);
        line(image_width - 1 - edge, 0, image_width - 1 - edge, image_height - 1);
    }
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_texture(screen().pixels(), m_image);
}

} // namespace

std::unique_ptr <effect_base> make_scrollercube() {
    return std::make_unique <scrollercube>();
}

} // namespace demoscene
