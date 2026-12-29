#pragma once

#include "display.hh"
#include "../text/text_mode_canvas.hh"

#include <cstddef>
#include <span>
#include <vector>

namespace demoscene {

/**
 * @brief A copper list: a colour for each scanline of a text screen, written to one DAC entry in
 *        the horizontal retrace, as Bas's copper programs write it.
 *
 * The DAC takes an entry's colour at its third write, the blue, which the programs write in the
 * retrace after the line: so scanline s shows line s - 1, the last line shows to the screen's
 * end, and a frame's scanline 0 shows the last line of the frame before, black on the first.
 * The list installs the screen's one retrace hook and removes it when it goes, so the screen
 * must outlive the list.
 */
class copper_list {
public:
    /// A list of @p lines black lines on DAC entry @p entry of @p screen.
    copper_list(text_mode_canvas& screen, int entry, std::size_t lines);
    copper_list(const copper_list&) = delete;            // the screen's hook holds this
    copper_list& operator=(const copper_list&) = delete;
    ~copper_list();

    /// The lines, for the frame to write.
    [[nodiscard]] std::span <dac_color> lines() noexcept { return m_lines; }
    /// The list's length: lines from the new length on are black, those before kept.
    void resize(std::size_t lines);
    /// Ends a frame, once its lines are written: its scanline 0 shows the last line of the frame
    /// before, black on the first.
    void finish_frame() noexcept;

private:
    text_mode_canvas& m_screen;
    std::vector <dac_color> m_lines;
    dac_color m_first;                      // what the frame's scanline 0 shows
    dac_color m_last;                       // the last line of the frame finished last
};

} // namespace demoscene
