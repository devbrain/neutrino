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
    static constexpr int phase_step = 125;
    static constexpr int cell_dots = 4;         // a cell's dots across and down
    static constexpr int dot_spacing = 4;       // pixels from a dot to the next
    static constexpr int flag_width = 16;
    static constexpr int flag_height = 10;
    static constexpr int sine_values = 255;

    void frame() override;

    std::array <float, sine_values> m_sin{};
    double m_steps = 0;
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
    const double seconds = seconds_since_last_frame(time());
    m_steps += seconds * 100;
    const auto frame = static_cast <int>(m_steps);
    const std::span <std::uint8_t> pixels = screen().pixels();
    constexpr int left = width / 2 - flag_width * cell_dots * dot_spacing / 2;
    constexpr int top = height / 2 - flag_height * cell_dots * dot_spacing / 2;
    for (int cell_y = 0; cell_y < flag_height; ++cell_y) {
        for (int cell_x = 0; cell_x < flag_width; ++cell_x) {
            const std::uint8_t color =
                swedish_flag[static_cast <std::size_t>(cell_y)][static_cast <std::size_t>(cell_x)];
            for (int dot_y = 0; dot_y < cell_dots; ++dot_y) {
                for (int dot_x = 0; dot_x < cell_dots; ++dot_x) {
                    const int column = cell_x * cell_dots + dot_x;
                    const int row = cell_y * cell_dots + dot_y;
                    const int phase = frame + column * phase_step + row * phase_step;
                    const float wave_x = m_sin[static_cast <std::size_t>((phase + column) % sine_values)];
                    const float wave_y = m_sin[static_cast <std::size_t>((phase + row) % sine_values)];
                    const auto x = static_cast <int>(static_cast <float>(left + column * dot_spacing) + wave_x);
                    const auto y = static_cast <int>(static_cast <float>(top + row * dot_spacing) + wave_y);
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
