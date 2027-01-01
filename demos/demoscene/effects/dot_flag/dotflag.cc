#include "flags.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A dot flag: a flag drawn as a grid of single dots, each moved by a sine whose phase runs
 *        along the grid, so a wave passes through the flag.
 *
 * The Swedish flag is 16x10 cells, blue with a yellow cross, each cell 4x4 dots 4 pixels apart:
 * 64x40 dots. Dot (u, v) is drawn at (4u + s(p + u), 4v + s(p + v)), s a sine of 10 pixels, two
 * periods over 255 steps, and p = frame + 125·(u + v), the frame counting up 100 a second. As
 * the phase climbs along the diagonal, neighbouring dots sit at neighbouring points of the wave,
 * which moves through the flag as the frame count climbs. The screen is cleared each frame.
 *
 * Port notes: dotflag.cpp by Johan Gardhage (retro-demoeffects).
 */
class dotflag final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    dotflag();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = 4·(u, v) + 10·sin(4π(t + 125(u + v) + (u, v)) / 255)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dotflag.cpp: the Swedish flag as 64x40 dots waving on a sine.";
    }

private:
    static constexpr int curve = 125;
    static constexpr int size = 4;
    static constexpr int flag_width = 16;
    static constexpr int flag_height = 10;
    static constexpr int sine_values = 255;

    void frame() override;

    std::array <float, sine_values> m_sin{};
    double m_frame_counter = 0;
};

// 1 blue, 2 yellow
constexpr std::array <std::array <std::uint8_t, 16>, 10> swedish_flag{{
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2},
    {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1},
}};

dotflag::dotflag()
    : screen_effect(window_320x240, frame_start::clear) {
    fill_sine_table(m_sin, {.amplitude = 10, .turns = 2});
    screen().set_palette_color(0, neutrino::color(0, 0, 0));
    screen().set_palette_color(1, neutrino::color(0, 0, 255));
    screen().set_palette_color(2, neutrino::color(255, 255, 0));
}

void dotflag::frame() {
    const double deltatime = seconds_since_last_frame(time());
    m_frame_counter += deltatime * 100;
    const auto frame = static_cast <int>(m_frame_counter);
    const std::span <std::uint8_t> pixels = screen().pixels();
    constexpr int xc = width / 2 - flag_width * size * size / 2;
    constexpr int yc = height / 2 - flag_height * size * size / 2;
    for (int y1 = 0; y1 < flag_height; ++y1) {
        for (int x1 = 0; x1 < flag_width; ++x1) {
            const std::uint8_t color = swedish_flag[static_cast <std::size_t>(y1)][static_cast <std::size_t>(x1)];
            for (int y2 = 0; y2 < size; ++y2) {
                for (int x2 = 0; x2 < size; ++x2) {
                    const int xp = x1 * size + x2;
                    const int yp = y1 * size + y2;
                    const int phase = frame + xp * curve + yp * curve;
                    const auto x = static_cast <int>(static_cast <float>(xc + xp * size)
                                                     + m_sin[static_cast <std::size_t>((phase + xp) % sine_values)]);
                    const auto y = static_cast <int>(static_cast <float>(yc + yp * size)
                                                     + m_sin[static_cast <std::size_t>((phase + yp) % sine_values)]);
                    pixels[static_cast <std::size_t>(y * width + x)] = color;
                }
            }
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_dotflag() {
    return std::make_unique <dotflag>();
}

} // namespace demoscene
