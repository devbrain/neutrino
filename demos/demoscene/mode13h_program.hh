#pragma once

#include "effects/effect_base.hh"
#include "retrace_clock.hh"
#include "screen.hh"

#include <neutrino/video/canvas/canvas.hh>

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/**
 * @brief What Bas van Gaalen's mode-13h programs share, for a port of one: a virtual screen of
 *        320x200 palette indices; the DAC's 256 entries, as the BIOS sets them for the mode until
 *        the program sets its own in 6 bits; and a frame a retrace, 70 a second, the virtual
 *        screen flipped to the VGA's after each.
 *
 * A program that clears its virtual screen at the start of each frame can leave it to the
 * base; one that keeps it, or clears it elsewhere, does what it does in its frame.
 */
class mode13h_program : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    /// What the base does with the virtual screen before each frame.
    enum class before_frame {
        clear,                              ///< fill it with 0
        keep                                ///< leave it as the last frame left it
    };

    explicit mode13h_program(before_frame before = before_frame::clear);

    /// The virtual screen: the palette indices, row by row, 320 a row.
    [[nodiscard]] std::span <std::uint8_t> virtual_screen() noexcept { return m_virscr; }
    /// DAC entry @p index set from the bytes @p r, @p g and @p b written to the DAC's data port,
    /// which keeps the low 6 bits of each, as the VGA's does: 64 is 0 again.
    void set_dac(int index, int r, int g, int b);
    /// The CRTC's maximum scan line register, its low five bits: each row of the virtual screen
    /// is shown on @p value + 1 of the display's 400 scanlines, from the first row. Mode 13h, as
    /// the BIOS sets it, has 1: 200 rows on two scanlines each; 3 shows the first 100 rows, each
    /// on four.
    /// @throws std::invalid_argument for a @p value past 31, or an even one, whose rows would
    ///         start halfway down a scanline pair the canvas shows as one row.
    void set_max_scan_line(int value);

private:
    /// The program's work for one retrace, on the virtual screen.
    virtual void frame() = 0;

    std::array <std::uint8_t, screen_pixel_count> m_virscr{};
    neutrino::indexed_canvas m_canvas;
    retrace_clock m_clock;
    before_frame m_before;
    int m_row_scans = 2;                    // scanlines a row is shown on
};

} // namespace demoscene
