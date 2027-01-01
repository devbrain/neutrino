#include "flags.hh"
#include "../../geometry/sine_table.hh"
#include "../../pictures/explorer_logo_small.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A smear: the dots of a small logo drawn where two sines move them, on a screen that is
 *        never cleared, so each pass's dots stay and the logo smears into ribbons.
 *
 * Every other pixel of every other row of the 102x32 logo is drawn as one dot: row y moved across
 * by tab[r] and column x down by tab[c], tab[i] = round(150·sin(2πi/750)) + 250. A row's index
 * is 5 on from the row two above it, a column's 5 on from the column two to its right, so the
 * logo is bent along both sines; each pass the rows' first index moves on by 5 and the columns'
 * by 7, round 750, so the bent logo slides and stretches across the 640x480 screen.
 *
 * Port notes: EFFECT by Bas van Gaalen ("Bitmap effect, no1"). It draws through the BGI's
 * SVGA256 driver in its 640x480 mode and erases nothing, its eraser left commented out. Enter
 * ends it, and it starts again on a cleared screen.
 */
class logo_smear final : public screen_effect {
public:
    logo_smear();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "dot (x + tab[r], y + tab[c]), tab[i] = round(150·sin(2πi / 750)) + 250, r += 5, c += 7 a pass";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT: the 102x32 logo as dots smeared across a 640x480 screen by two sines, never cleared.";
    }

private:
    static constexpr int width = vga_640x480.size.width;
    static constexpr int sine_length = 750;
    static constexpr int sine_amplitude = 150;
    static constexpr int sine_offset = 250;
    static constexpr int row_step = 5;
    static constexpr int column_step = 5;
    static constexpr int row_speed = 5;
    static constexpr int column_speed = 7;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void start();

    std::array <int, sine_length + 1> m_sine{};
    int m_row_phase = 0;
    int m_column_phase = 0;
};

logo_smear::logo_smear()
    : screen_effect(vga_640x480, frame_start::keep) {
    fill_sine_table(m_sine, {.amplitude = sine_amplitude, .offset = sine_offset, .period = sine_length});
    screen().set_palette(0, explorer_logo_small::palette());
    start();
}

void logo_smear::start() {
    screen().clear();
    m_row_phase = 100;
    m_column_phase = 500;
}

void logo_smear::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void logo_smear::frame() {
    const auto& picture = explorer_logo_small::pixels();
    const auto pixels = screen().pixels();
    m_row_phase = (m_row_phase + row_speed) % sine_length;
    m_column_phase = (m_column_phase + column_speed) % sine_length;
    int row_phase = m_row_phase;
    for (int y = 0; y <= 31; y += 2) {
        const int shift_x = m_sine[static_cast <std::size_t>(row_phase)];
        row_phase = (row_phase + row_step) % sine_length;
        int column_phase = m_column_phase;
        for (int x = 101; x >= 0; x -= 2) {
            const int shift_y = m_sine[static_cast <std::size_t>(column_phase)];
            column_phase = (column_phase + column_step) % sine_length;
            pixels[static_cast <std::size_t>((y + shift_y) * width + x + shift_x)] =
                picture[static_cast <std::size_t>(y * explorer_logo_small::width + x)];
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_logo_smear() {
    return std::make_unique <logo_smear>();
}

} // namespace demoscene
