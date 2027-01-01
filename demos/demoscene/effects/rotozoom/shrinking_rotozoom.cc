#include "rotozooms.hh"
#include "../../pictures/aardvark_picture.hh"
#include "../../raster/draw_picture.hh"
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
 * @brief A rotozoomer whose step grows with its angle, so the texture turns and shrinks together.
 *
 * The texture is 256 by 256: the picture's first 256 columns, black below it. A retrace draws the
 * screen with the steps IncX = Round(4·d·sin d°) and IncY = Round(4·d·cos d°) of the degree d,
 * which goes from 0 to 360 and back, one a retrace. The top row starts at PosX = -160·IncX and
 * PosY = -100·IncY, and each row below steps them by IncY and -IncX, a quarter turn from the step
 * along a row, in 16 bits. Along a row one 32-bit sum, PosX above PosY, steps by IncX above IncY,
 * so one addition moves both coordinates, a carry out of the low half moving the high one; each
 * pixel takes its texel from the top byte of each half, the high half's a row, the low half's a
 * column. The step is 4·d/256 texels long: at d near 64 a texel is a pixel, and at 360 the
 * picture has shrunk to 5.6 texels a pixel, tiled over the screen.
 *
 * Port notes: TEXTURE by Stefan Ohrhallinger (The Faker of AARDVARK), with AARDVARK's mascot. The
 * program asked for the screen's size first; here it is 320x200, the one it is made for. Enter,
 * the key that ended it, starts it again.
 */
class shrinking_rotozoom final : public screen_effect {
public:
    shrinking_rotozoom();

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

shrinking_rotozoom::shrinking_rotozoom()
    : screen_effect(mode_13h),
      m_texture(static_cast <std::size_t>(texture_side * texture_side)) {
    draw_picture(m_texture, texture_side, 0, 0, aardvark_picture());    // its top left, the rest cut off
    start();
}

void shrinking_rotozoom::start() {
    new_screen().set_palette(0, to_dac_colors(aardvark_picture().palette));
    m_degree = 0;
    m_direction = 1;
}

void shrinking_rotozoom::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void shrinking_rotozoom::frame() {
    const double angle = m_degree / 180.0 * std::numbers::pi;
    put_texture(static_cast <std::int16_t>(std::lround(4 * m_degree * std::sin(angle))),
                static_cast <std::int16_t>(std::lround(4 * m_degree * std::cos(angle))));
    m_degree += m_direction;
    if (m_degree == 0 || m_degree == 360) {
        m_direction = -m_direction;
    }
}

void shrinking_rotozoom::put_texture(std::int16_t inc_x, std::int16_t inc_y) {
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

std::unique_ptr <effect_base> make_shrinking_rotozoom() {
    return std::make_unique <shrinking_rotozoom>();
}

} // namespace demoscene
