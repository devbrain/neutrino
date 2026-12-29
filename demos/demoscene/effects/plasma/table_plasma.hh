#pragma once

#include "../effect_base.hh"
#include "../../retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>

#include <array>
#include <cstdint>
#include <vector>

namespace demoscene {

/**
 * @brief What Bas van Gaalen's table plasmas (PLASMA, PLASMA1, PLASMA2) share: their sine
 *        tables, and the VGA screen they write to.
 *
 * Each program unchains the VGA and leaves its map mask on all four planes, so a byte written
 * lights four pixels side by side: a row is 80 cells. It sets the CRTC's maximum scan line, so a
 * row of cells is that many scanlines of the 400 the screen scans, plus one. The program writes
 * its cells to memory() a retrace, 70 a second; render() shows what memory holds as the VGA scans
 * it, the rows past the last written black, as the program's mode set cleared them.
 */
class table_plasma : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    static constexpr int columns = 80;      // a byte a cell, four pixels wide
    static constexpr int scanlines = 400;

    /// A screen whose rows of cells are @p row_scanlines scanlines tall.
    explicit table_plasma(int row_scanlines);

    /// stab1[x] = round(sin(2 pi x / 255) * 128) + 128, as a byte: 256 at the top wraps to 0.
    static const std::array <std::uint8_t, 256> stab1;
    /// stab2[x] = round(cos(2 pi x / 255) * 128) + 128, as a byte.
    static const std::array <std::uint8_t, 256> stab2;

    /// The cell at column @p x of row @p y.
    [[nodiscard]] std::uint8_t& memory(int x, int y);
    /// DAC entry @p index set from the components the program gives the DAC, of which the DAC
    /// keeps the low 6 bits.
    void set_dac(int index, int r, int g, int b);

private:
    /// What the program does once a retrace: its next picture, written to memory().
    virtual void retrace() = 0;

    int m_row_scanlines;
    int m_rows;                             // the rows the 400 scanlines show, the last cut off
    std::vector <std::uint8_t> m_memory;
    neutrino::indexed_canvas m_canvas;
    retrace_clock m_clock;
};

} // namespace demoscene
