#include "rotozooms.hh"
#include "../../pictures/kewlaard_picture.hh"
#include "../../raster/pictures.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

constexpr int texture_side = 256;

/**
 * @brief TEXTURE by Stefan Ohrhallinger (The Faker of AARDVARK): the screen textured with
 *        AARDVARK's mascot, turning and shrinking as the angle grows, then turning back.
 *
 * The program copies the picture's first 256 columns into a texture of 256 by 256, black below
 * it. After each retrace it draws the screen with the steps IncX = Round(4·d·sin d°) and
 * IncY = Round(4·d·cos d°) of its degree d, which goes from 0 to 360 and back, one a retrace.
 * The top row starts at PosX = -160·IncX and PosY = -100·IncY, and each row below steps them by
 * IncY and -IncX, in 16 bits. Along a row its pixels step one 32-bit sum, PosX above PosY, by
 * IncX above IncY, so that a carry out of the low half moves the high one, and each pixel takes
 * its texel from the top byte of each half: the high half's a row, the low half's a column. At
 * d near 64 a texel is a pixel; past it the picture shrinks, to 5.6 texels a pixel at 360. The
 * program asked
 * for the screen's size first; here it is 320x200, the one it is made for. Its sines and cosines
 * are Reals; here they are doubles, which round to the same integers, as no step comes within
 * 10^-3 of a half. The program ran until a key; Enter ends it, and it starts again.
 */
class texture_screen final : public screen_effect {
public:
    texture_screen();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "row = (IncX·(x - 159) + IncY·y) / 256, column = (IncY·(x - 99) - IncX·y) / 256, IncX = 4d·sin d°, "
               "IncY = 4d·cos d°";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "TEXTURE: AARDVARK's mascot tiled over the whole screen, turning and shrinking as the angle grows, "
               "then back.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // The program from its start: mode 13h set, the picture's palette loaded, the degree 0.
    void start();
    // PutTexture: the screen drawn with the steps @p inc_x and @p inc_y.
    void put_texture(std::int16_t inc_x, std::int16_t inc_y);

    std::vector <std::uint8_t> m_texture;   // 256 by 256: the picture's first 256 columns, black below
    int m_degree = 0;
    int m_direction = 1;
};

texture_screen::texture_screen()
    : screen_effect(mode_13h),
      m_texture(static_cast <std::size_t>(texture_side * texture_side)) {
    draw_picture(m_texture, texture_side, 0, 0, kewlaard_picture());    // its top left, the rest cut off
    start();
}

void texture_screen::start() {
    new_screen().set_palette(0, dac_palette(kewlaard_picture().palette));
    m_degree = 0;
    m_direction = 1;
}

void texture_screen::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void texture_screen::frame() {
    const double angle = m_degree / 180.0 * std::numbers::pi;
    put_texture(static_cast <std::int16_t>(std::lround(4 * m_degree * std::sin(angle))),
                static_cast <std::int16_t>(std::lround(4 * m_degree * std::cos(angle))));
    m_degree += m_direction;
    if (m_degree == 0 || m_degree == 360) {
        m_direction = -m_direction;
    }
}

void texture_screen::put_texture(std::int16_t inc_x, std::int16_t inc_y) {
    const std::uint32_t step = static_cast <std::uint32_t>(static_cast <std::uint16_t>(inc_x)) << 16 |
                               static_cast <std::uint16_t>(inc_y);
    auto pos_x = static_cast <std::uint16_t>(-(screen_width / 2) * inc_x);
    auto pos_y = static_cast <std::uint16_t>(-(screen_height / 2) * inc_y);
    for (int y = 0; y < screen_height; ++y) {
        const std::span <std::uint8_t> row = screen().row(y);
        std::uint32_t sum = static_cast <std::uint32_t>(pos_x) << 16 | pos_y;
        for (std::uint8_t& pixel : row) {
            sum += step;
            pixel = m_texture[(sum >> 16 & 0xff00) | (sum >> 8 & 0xff)];
        }
        pos_x = static_cast <std::uint16_t>(pos_x + inc_y);
        pos_y = static_cast <std::uint16_t>(pos_y - inc_x);
    }
}

} // namespace

std::unique_ptr <effect_base> make_texture_screen() {
    return std::make_unique <texture_screen>();
}

} // namespace demoscene
