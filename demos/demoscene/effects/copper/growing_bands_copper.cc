#include "coppers.hh"
#include "../../retrace_clock.hh"
#include "../../text_mode_canvas.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief COPPER, COPPER2 and COPPER3 by Bas van Gaalen: copper bars that grow, a ramp of one
 *        colour, then of two, then of three, and so on down the screen, written to DAC entry 0
 *        on each scanline from the vertical retrace, behind the text mode DOS left.
 *
 * The three are one loop: COPPER's cyan ramp on 278 scanlines in assembler, COPPER2's red on 380
 * in assembler, eight frames a call, and COPPER3's yellow on 380 in Pascal; T moves to the next.
 * The DAC takes an entry's colour at its third write: a line's red and green are written before
 * the line, its blue in the horizontal retrace after it, so a line's colour shows from the next
 * scanline on, the last's to the screen's end and the next frame's first. The text DOS left on
 * the screen is not known: the screen shows clear, as after CLS, the cursor blinking at its top
 * left.
 */
class growing_bands_copper final : public effect_base {
public:
    growing_bands_copper();
    growing_bands_copper(const growing_bands_copper&) = delete;     // the retrace hook holds this
    growing_bands_copper& operator=(const growing_bands_copper&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line l: pal[l - (1 + 2 + ... + n)], n the most with 1 + 2 + ... + n ≤ l";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    static constexpr int ramp = 28;         // the colours a program's table holds

    struct program {
        std::array <std::uint8_t, 3 * ramp> pal;
        int lines;
    };

    void set_program(std::size_t index);

    static const std::array <program, 3> programs;
    std::size_t m_program = 0;
    std::vector <neutrino::color> m_lines;
    neutrino::color m_first_line{0, 0, 0};      // what scanline 0 shows: the frame before's last line
    neutrino::color m_last_line{0, 0, 0};       // the last line the frame shown wrote
    text_mode_canvas m_screen = text_mode_canvas::create(text_mode::vga_80x25);
    retrace_clock m_clock;
};

const std::array <growing_bands_copper::program, 3> growing_bands_copper::programs{{
    {{2, 4, 4, 4, 8, 8, 6, 12, 12, 8, 16, 16, 10, 20, 20, 12, 24, 24, 14, 28, 28, 16, 32, 32,
      18, 36, 36, 20, 40, 40, 22, 44, 44, 24, 48, 48, 26, 52, 52, 26, 52, 52, 28, 56, 56,
      28, 56, 56, 30, 60, 60, 30, 60, 60, 30, 60, 60, 33, 63, 63, 33, 63, 63, 33, 63, 63,
      33, 63, 63, 33, 63, 63, 30, 60, 60, 28, 56, 56, 26, 52, 52, 24, 48, 48}, 278},
    {{4, 2, 2, 8, 4, 4, 12, 6, 6, 16, 8, 8, 20, 10, 10, 24, 12, 12, 28, 14, 14, 32, 16, 16,
      36, 18, 18, 40, 20, 20, 44, 22, 22, 48, 24, 24, 52, 26, 26, 52, 26, 26, 56, 28, 28,
      56, 28, 28, 60, 30, 30, 60, 30, 30, 60, 30, 30, 63, 33, 33, 63, 33, 33, 63, 33, 33,
      63, 33, 33, 63, 33, 33, 60, 30, 30, 56, 28, 28, 52, 26, 26, 48, 24, 24}, 380},
    {{4, 4, 2, 8, 8, 4, 12, 12, 6, 16, 16, 8, 20, 20, 10, 24, 24, 12, 28, 28, 14, 32, 32, 16,
      36, 36, 18, 40, 40, 20, 44, 44, 22, 48, 48, 24, 52, 52, 26, 52, 52, 26, 56, 56, 28,
      56, 56, 28, 60, 60, 30, 60, 60, 30, 60, 60, 30, 63, 63, 33, 63, 63, 33, 63, 63, 33,
      63, 63, 33, 63, 63, 33, 60, 60, 30, 56, 56, 28, 52, 52, 26, 48, 48, 24}, 380},
}};

growing_bands_copper::growing_bands_copper() {
    set_program(0);
    m_screen.on_horizontal_retrace([this](text_mode_canvas& screen, int scanline) {
        // Scanline s shows line s - 1; the last line shows to the screen's end and the next frame's
        // scanline 0, which on the first frame keeps the black DOS left.
        const auto last = static_cast <int>(m_lines.size()) - 1;
        if (scanline == 0) {
            screen.set_dac_color(0, m_first_line);
        } else {
            screen.set_dac_color(0, m_lines[static_cast <std::size_t>(std::min(scanline - 1, last))]);
        }
    });
}

// The lines a pass writes: bar n, from 1, is the table's first n colours.
void growing_bands_copper::set_program(std::size_t index) {
    m_program = index;
    const program& p = programs[index];
    m_lines.clear();
    for (int bar = 1; static_cast <int>(m_lines.size()) < p.lines; ++bar) {
        for (int c = 0; c < bar && static_cast <int>(m_lines.size()) < p.lines; ++c) {
            const std::size_t at = static_cast <std::size_t>(3 * c);
            m_lines.push_back(neutrino::from_vga6(p.pal[at], p.pal[at + 1], p.pal[at + 2]));
        }
    }
}

std::string_view growing_bands_copper::description() const noexcept {
    switch (m_program) {
    case 0: return "COPPER: copper bars growing a cyan ramp longer each, on 278 scanlines behind the text.";
    case 1: return "COPPER2: copper bars growing a red ramp longer each, on 380 scanlines behind the text.";
    default: return "COPPER3: copper bars growing a yellow ramp longer each, on 380 scanlines, in Pascal.";
    }
}

void growing_bands_copper::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        set_program((m_program + 1) % programs.size());
    }
    for (int i = m_clock.advance(dt); i > 0; --i) {
        m_screen.vertical_retrace();
        m_first_line = m_last_line;
        m_last_line = m_lines.back();
    }
}

void growing_bands_copper::render(const neutrino::rect& viewport) {
    m_screen.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_growing_bands_copper() {
    return std::make_unique <growing_bands_copper>();
}

} // namespace demoscene
