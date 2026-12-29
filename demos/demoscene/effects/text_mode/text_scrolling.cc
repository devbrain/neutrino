#include "text_scrolling.hh"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace demoscene {

void shift_left(text_mode_canvas& screen, int row, int cells) {
    if (cells < 0 || cells > text_mode_canvas::columns) {
        throw std::invalid_argument("shift_left: " + std::to_string(cells) + " cells is not 0 to a row's columns");
    }
    text_cell* first = &screen.cell(0, row);
    static_cast <void>(screen.cell(text_mode_canvas::columns - 1, row));    // the row's end in memory too
    if (cells > 0) {                        // a copy onto itself is not std::copy's to make
        std::copy(first + cells, first + text_mode_canvas::columns, first);
    }
}

} // namespace demoscene
