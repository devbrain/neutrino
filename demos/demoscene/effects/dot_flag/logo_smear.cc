#include "flags.hh"
#include "../../bas_logo.hh"
#include "../../retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <algorithm>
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
class logo_smear final : public effect_base {
public:
    logo_smear();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "dot (x + tab[r], y + tab[c]), tab[i] = round(150·sin(2πi / 750)) + 250, r += 5, c += 7 a pass";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT: the 102x32 logo as dots smeared across a 640x480 screen by two sines, never cleared.";
    }

private:
    static constexpr int width = 640;
    static constexpr int height = 480;
    static constexpr int len = 750;
    static constexpr int amp = 150;
    static constexpr int ofs = 250;
    static constexpr int xstep = 5;
    static constexpr int ystep = 5;
    static constexpr int xspd = 5;
    static constexpr int yspd = 7;

    void start();
    void pass();

    std::array <int, len + 1> m_tab{};
    std::array <std::uint8_t, width * height> m_screen{};
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create({width, height});
    retrace_clock m_clock{60};
    int m_xstart = 0;
    int m_ystart = 0;
};

logo_smear::logo_smear() {
    for (int i = len; i >= 0; --i) {
        // Pascal's round: halves away from 0
        const double s = std::sin(i * (2 * std::numbers::pi) / len);
        m_tab[static_cast <std::size_t>(i)] = static_cast <int>(std::lround(s * amp)) + ofs;
    }
    const auto& palette = bas_logo::palette();
    for (std::size_t i = 0; i < 256; ++i) {
        m_canvas.set_palette_color(static_cast <int>(i),
                                   neutrino::from_vga6(palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]));
    }
    start();
}

void logo_smear::start() {
    m_screen.fill(0);
    m_xstart = 100;
    m_ystart = 500;
}

void logo_smear::pass() {
    const auto& picture = bas_logo::pixels();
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
            m_screen[static_cast <std::size_t>((y + j) * width + x + i)] =
                picture[static_cast <std::size_t>(y * bas_logo::width + x)];
        }
    }
}

void logo_smear::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        pass();
    }
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void logo_smear::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < height; ++y) {
            const auto row = px.row(y);
            std::copy_n(m_screen.begin() + y * width, width, row.begin());
        }
    }
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_logo_smear() {
    return std::make_unique <logo_smear>();
}

} // namespace demoscene
