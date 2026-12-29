#pragma once

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <stdexcept>

/**
 * Scrolls and stretches: the elements of a row, a bitmap or a screen moved along it, as the
 * ports' copies move them.
 */
namespace demoscene {

/**
 * The elements of @p range moved @p by places towards its front, as a copy from the front moves
 * them: the first @p by are lost and the last @p by keep their values, for the caller to write.
 * A screen of rows scrolls up by a row given a row's width.
 * @throws std::out_of_range for a @p by past the range's size.
 */
template <std::ranges::random_access_range Range>
    requires std::ranges::sized_range <Range>
void scroll_left(Range&& range, std::size_t by) {
    const auto size = static_cast <std::size_t>(std::ranges::size(range));
    if (by > size) {
        throw std::out_of_range("scroll_left: a shift past the range");
    }
    const auto first = std::ranges::begin(range);
    std::copy(first + static_cast <std::ptrdiff_t>(by), first + static_cast <std::ptrdiff_t>(size), first);
}

/**
 * The elements of @p range moved @p by places towards its back, as a copy from the back moves
 * them: the last @p by are lost and the first @p by keep their values.
 * @throws std::out_of_range for a @p by past the range's size.
 */
template <std::ranges::random_access_range Range>
    requires std::ranges::sized_range <Range>
void scroll_right(Range&& range, std::size_t by) {
    const auto size = static_cast <std::size_t>(std::ranges::size(range));
    if (by > size) {
        throw std::out_of_range("scroll_right: a shift past the range");
    }
    const auto first = std::ranges::begin(range);
    const auto last = first + static_cast <std::ptrdiff_t>(size);
    std::copy_backward(first, last - static_cast <std::ptrdiff_t>(by), last);
}

/**
 * STRSCR's differential stretch: a pen starts at row @p start, and each source row y of the
 * @p rows whose step(y) is above 0 moves it down by that step and is drawn there, as
 * draw(y, pen, step); a row whose step is 0 or less is not drawn.
 */
template <typename Step, typename Draw>
void stretch_rows(int rows, int start, Step&& step, Draw&& draw) {
    int pen = start;
    for (int y = 0; y < rows; ++y) {
        const int by = step(y);
        if (by > 0) {
            pen += by;
            draw(y, pen, by);
        }
    }
}

} // namespace demoscene
