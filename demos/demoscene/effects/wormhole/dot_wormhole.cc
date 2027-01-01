#include "wormholes.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A tunnel of dotted rings whose centres follow a sine, so the tunnel bends.
 *
 * A frame draws rings from radius 10 out to 210, each of 51 dots, one every 5 of the 256 angle
 * steps. The gap to the next ring starts at 2 and grows by 1, and the colour by 10, each time the
 * radius reaches a multiple of 5, so the rings spread out and brighten towards the viewer. The
 * ring of radius r is centred off the screen's middle by a third of u_3d's cosine table at
 * x + 200 - r across and of its sine table at y + 200 - r down: the smaller, further rings read
 * the tables further along, so the tunnel curves, and x and y stepping on by 4 and 5 a frame move
 * the curve. Dots off the screen are dropped; the page is copied to the screen and cleared.
 *
 * Port notes: WORMHOL1 by Bas van Gaalen. Its sums are Pascal words, so an index below 0 wraps
 * round 65536 before its remainder by 255 is taken. Enter ends it, and it starts again.
 */
class dot_wormhole final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(r, a) = (160 + c(x + 200 - r)/3 + r·cos a, 100 + s(y + 200 - r)/3 + r·sin a)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "WORMHOL1: rings of dots strung along a sine into a bending tunnel.";
    }

private:
    static constexpr int angle_step = 5;
    static constexpr int x_step = 4;
    static constexpr int y_step = 5;

    retrace_task run() override;
    // drawpolar: a dot at @p angle of the ring of @p radius about (@p x0, @p y0) from the middle
    void draw_polar(std::uint16_t x0, std::uint16_t y0, std::uint16_t radius, std::uint16_t angle, std::uint8_t color);

    std::array <std::uint8_t, screen_pixel_count> m_page{};
};

void dot_wormhole::draw_polar(std::uint16_t x0, std::uint16_t y0, std::uint16_t radius, std::uint16_t angle,
                              std::uint8_t color) {
    const trig_tables& tables = negated_trig_tables();
    const auto x = static_cast <std::uint16_t>(tables.cosine[angle] * radius / trig_table_one + x0 + screen_width / 2);
    if (x >= screen_width) {
        return;
    }
    const auto y = static_cast <std::uint16_t>(tables.sine[angle] * radius / trig_table_one + y0 + screen_height / 2);
    if (y >= screen_height) {
        return;
    }
    m_page[static_cast <std::size_t>(y * screen_width + x)] = color;
}

retrace_task dot_wormhole::run() {
    set_mode_13h();
    for (int i = 1; i <= 255; ++i) {
        screen().set_palette_color(i, dac_color(15 + (i >> 1), 15 + (i >> 1), 20 + (i >> 1)));
    }
    clear(m_page);
    std::uint16_t x = 30;
    std::uint16_t y = 90;
    do {
        std::uint8_t color = 5;
        std::uint8_t ring_step = 2;
        std::uint16_t radius = 10;
        while (radius < 220) {
            for (std::uint16_t angle = 0; angle < 255; angle = static_cast <std::uint16_t>(angle + angle_step)) {
                const auto back = static_cast <std::uint16_t>(200 - radius);
                const int centre_x = negated_trig_tables().cosine[static_cast <std::uint16_t>(x + back) % 255] / 3;
                const int centre_y = negated_trig_tables().sine[static_cast <std::uint16_t>(y + back) % 255] / 3;
                draw_polar(static_cast <std::uint16_t>(centre_x), static_cast <std::uint16_t>(centre_y), radius,
                           angle, color);
            }
            radius = static_cast <std::uint16_t>(radius + ring_step);
            if (radius % 5 == 0) {
                ++ring_step;
                color = static_cast <std::uint8_t>(color + 10);
            }
        }
        x = static_cast <std::uint16_t>(x_step + x % 255);
        y = static_cast <std::uint16_t>(y_step + y % 255);
        flip(m_page, screen().pixels());
        clear(m_page);
        co_await wait_retrace();
    } while (!key_pressed());
    clear_keys();
}

} // namespace

std::unique_ptr <effect_base> make_dot_wormhole() {
    return std::make_unique <dot_wormhole>();
}

} // namespace demoscene
