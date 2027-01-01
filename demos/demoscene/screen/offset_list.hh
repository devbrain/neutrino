#pragma once

#include "screen.hh"

#include <cstddef>
#include <span>
#include <vector>

namespace demoscene {

/**
 * @brief An offset list: the CRTC's offset for each scanline of a screen, set in the horizontal
 *        retrace before it, as Bas's hardware stretcher sets it.
 *
 * Line s is the offset from the start of scanline s on, which a row starting there counts from
 * the row before; the last line's holds to the screen's end, and a list of no lines leaves the
 * offset as it is. The list installs the screen's one retrace hook and removes it when it goes,
 * so the screen must outlive the list, and nothing else may set the hook while it lives. The hook
 * is the screen's: a screen moved takes it, and one made again (new_screen()) has none.
 */
class offset_list {
public:
    /// A list of @p lines lines on @p s, each the screen's width: its rows one after another.
    offset_list(screen& s, std::size_t lines);
    offset_list(const offset_list&) = delete;            // the screen's hook holds this
    offset_list& operator=(const offset_list&) = delete;
    ~offset_list();

    /// The lines, in pixels, for the frame to write.
    [[nodiscard]] std::span <int> lines() noexcept { return m_lines; }
    /// Sets the list's length: lines past the old length start as the screen's width.
    void resize(std::size_t lines);

private:
    screen& m_screen;
    std::vector <int> m_lines;
};

} // namespace demoscene
