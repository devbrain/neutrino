#include "flags.hh"
#include "../../bas_logo.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT by Bas van Gaalen ("Bitmap effect, no1"): every other pixel of every other row
 *        of the 102x32 logo drawn as a dot on a 640x480 screen, each row moved across by a sine
 *        and each column down by it, the sines' phases moving on each pass; the screen is never
 *        cleared, so the dots smear the logo into ribbons.
 *
 * The sine has 751 entries, round(sin(i·2π/750)·150) + 250. Each pass the rows' phase moves on by
 * 5 and the columns' by 7, round 750; row y's dots are 5 entries of the sine further on than the
 * row two above, and a column's 5 further on than the column two to its right. The program draws
 * through the BGI's SVGA256 driver in its 640x480 mode, as fast as it runs; it erases nothing,
 * its eraser left commented out. Here a pass takes a retrace of the 60 a second the VGA shows
 * 480 lines at. The program ran until a key; Enter ends it, and it starts again.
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
    static constexpr int len = 750;
    static constexpr int amp = 150;
    static constexpr int ofs = 250;
    static constexpr int xstep = 5;
    static constexpr int ystep = 5;
    static constexpr int xspd = 5;
    static constexpr int yspd = 7;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void start();

    std::array <int, len + 1> m_tab{};
    int m_xstart = 0;
    int m_ystart = 0;
};

logo_smear::logo_smear()
    : screen_effect(vga_640x480, frame_start::keep) {
    for (int i = len; i >= 0; --i) {
        // Pascal's round: halves away from 0
        const double s = std::sin(i * (2 * std::numbers::pi) / len);
        m_tab[static_cast <std::size_t>(i)] = static_cast <int>(std::lround(s * amp)) + ofs;
    }
    const auto& palette = bas_logo::palette();
    for (std::size_t i = 0; i < 256; ++i) {
        screen().set_palette_color(static_cast <int>(i),
                                   dac_color(palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]));
    }
    start();
}

void logo_smear::start() {
    screen().clear();
    m_xstart = 100;
    m_ystart = 500;
}

void logo_smear::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void logo_smear::frame() {
    const auto& picture = bas_logo::pixels();
    const auto pixels = screen().pixels();
    m_xstart = (m_xstart + xspd) % len;
    m_ystart = (m_ystart + yspd) % len;
    int xidx = m_xstart;
    for (int y = 0; y <= 31; y += 2) {
        const int i = m_tab[static_cast <std::size_t>(xidx)];
        xidx = (xidx + xstep) % len;
        int yidx = m_ystart;
        for (int x = 101; x >= 0; x -= 2) {
            const int j = m_tab[static_cast <std::size_t>(yidx)];
            yidx = (yidx + ystep) % len;
            pixels[static_cast <std::size_t>((y + j) * width + x + i)] =
                picture[static_cast <std::size_t>(y * bas_logo::width + x)];
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_logo_smear() {
    return std::make_unique <logo_smear>();
}

} // namespace demoscene
