#include "coppers.hh"
#include "copper_ramps.hh"
#include "../../screen/copper_list.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <neutrino/input/input_snapshot.hh>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Growing copper bars: DAC entry 0, the text screen's background and border, set on every
 *        scanline from a list of colours that makes bars of one line, then two, then three and so
 *        on down the screen, each a ramp from its first colour.
 *
 * Line l takes the ramp's entry l less the largest 1 + 2 + ... + n not above it, so bar n is the
 * ramp's first n colours. The list is worked out once; each frame, from the vertical retrace on,
 * it goes to entry 0 a scanline at a time as the beam draws the screen. The three programs
 * differ only in the ramp and the lines: COPPER's cyan on 278 scanlines, COPPER2's red on 380
 * and COPPER3's yellow on 380.
 *
 * Port notes: COPPER, COPPER2 and COPPER3 by Bas van Gaalen, the first two in assembler, COPPER2
 * eight frames a call, the third in Pascal; here they are one loop, and T moves to the next. The
 * DAC takes an entry's colour at its third write, and a line's red and green are written before
 * the line, its blue in the horizontal retrace after it, so a line's colour shows from the next
 * scanline on, the last one's to the screen's end and on the next frame's first.
 */
class growing_bands_copper final : public text_screen_effect {
public:
    growing_bands_copper();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "line l: pal[l - (1 + 2 + ... + n)], n the most with 1 + 2 + ... + n ≤ l";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    struct program {
        const std::array <dac_color, 28>& ramp;
        std::size_t lines;
    };

    void set_program(std::size_t index);

    static const std::array <program, 3> programs;
    std::size_t m_program = 0;
    copper_list m_copper{screen(), 0, 0};
};

const std::array <growing_bands_copper::program, 3> growing_bands_copper::programs{{
    {copper_cyan_ramp, 278},
    {copper_red_ramp, 380},
    {copper_yellow_ramp, 380},
}};

growing_bands_copper::growing_bands_copper()
    : text_screen_effect(text_mode::vga_80x25) {
    set_program(0);
}

// The lines a pass writes: bar n, from 1, is the ramp's first n colours.
void growing_bands_copper::set_program(std::size_t index) {
    m_program = index;
    const program& p = programs[index];
    m_copper.resize(p.lines);
    const std::span <dac_color> lines = m_copper.lines();
    for (std::size_t l = 0; l < lines.size(); ++l) {
        lines[l] = p.ramp[static_cast <std::size_t>(growing_band_colour(static_cast <int>(l)))];
    }
}

std::string_view growing_bands_copper::description() const noexcept {
    switch (m_program) {
    case 0: return "COPPER: copper bars growing a cyan ramp longer each, on 278 scanlines behind the text.";
    case 1: return "COPPER2: copper bars growing a red ramp longer each, on 380 scanlines behind the text.";
    default: return "COPPER3: copper bars growing a yellow ramp longer each, on 380 scanlines, in Pascal.";
    }
}

void growing_bands_copper::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        set_program((m_program + 1) % programs.size());
    }
}

void growing_bands_copper::frame() {
    m_copper.finish_frame();
}

} // namespace

std::unique_ptr <effect_base> make_growing_bands_copper() {
    return std::make_unique <growing_bands_copper>();
}

} // namespace demoscene
