#pragma once

#include "display.hh"
#include "../text/text_mode_canvas.hh"

#include <cstddef>
#include <span>
#include <vector>

namespace demoscene {

/**
 * @brief A copper list: a colour for each scanline of a text screen, written to one DAC entry,
 *        or to a few together, in the horizontal retrace, as Bas's copper programs write them.
 *
 * The DAC takes an entry's colour at its third write, the blue, which the programs write in the
 * retrace after the line: so scanline s shows line s - 1, the last line shows to the screen's
 * end, and a frame's scanline 0 shows the last line of the frame before; on the first, the
 * entry's colour as the screen held it when the list was made. The list installs the screen's
 * one retrace hook and removes it when it goes, so the screen must outlive the list, and nothing
 * else may set the hook while it lives. The hook is the screen's: a screen moved takes it, and
 * one made again (new_screen()) has none.
 */
class copper_list {
public:
    /// A list of @p lines black lines on DAC entry @p entry of @p screen, or on the @p entries
    /// entries from it, each with lines of its own.
    /// @throws std::out_of_range unless the entries are in the DAC's 256 and there is one at least.
    copper_list(text_mode_canvas& screen, int entry, std::size_t lines, int entries = 1);
    copper_list(const copper_list&) = delete;            // the screen's hook holds this
    copper_list& operator=(const copper_list&) = delete;
    ~copper_list();

    /// The lines of DAC entry entry + @p k, for the frame to write.
    /// @throws std::out_of_range for a @p k past the list's entries.
    [[nodiscard]] std::span <dac_color> lines(int k = 0);
    /// The list's length: lines from the new length on are black, those before kept.
    void resize(std::size_t lines);
    /// Ends a frame, once its lines are written: its scanline 0 shows the last line of the frame
    /// before, on the first the entry's colour as the screen held it.
    void finish_frame() noexcept;

private:
    struct entry_lines {
        std::vector <dac_color> lines;
        dac_color first;                    // what the frame's scanline 0 shows
        dac_color last;                     // the last line of the frame finished last
    };

    text_mode_canvas& m_screen;
    int m_entry;
    std::vector <entry_lines> m_entries;
};

} // namespace demoscene
