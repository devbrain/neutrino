#pragma once

#include <euler/dda/dda_traits.hh>

#include <algorithm>

/**
 * The circle steps oldskewlish's framework draws by, and the mirrorings its circles and ellipses
 * share.
 */
namespace demoscene {

/// A point of the top right octant's steps, and whether y fell to reach it.
struct circle_step {
    int x = 0;
    int y = 0;
    bool stepped_down = false;
};

/**
 * @brief oldskewlish's circle steps: from (0, r), x one more each step and y one less where the
 *        decision, 3 - 2r at the start, is not below 0; it gains 4x + 6, or 4(x - y) + 10 where
 *        y falls. The steps stop at the first point whose x is not below its y.
 */
class circle_step_iterator : public euler::dda::dda_iterator_base <circle_step_iterator, circle_step, int> {
public:
    explicit circle_step_iterator(int radius) noexcept
        : m_step{0, radius, false}, m_decision(3 - 2 * radius) {
    }

    [[nodiscard]] circle_step operator*() const noexcept { return m_step; }

    circle_step_iterator& operator++() noexcept {
        if (m_step.x >= m_step.y) {
            done_ = true;
            return *this;
        }
        m_step.stepped_down = m_decision >= 0;
        if (m_step.stepped_down) {
            --m_step.y;
            m_decision += 4 * (m_step.x - m_step.y) + 10;
        } else {
            m_decision += 4 * m_step.x + 6;
        }
        ++m_step.x;
        return *this;
    }

private:
    circle_step m_step;
    int m_decision;
};

/// The range of circle_step_iterator.
struct circle_step_range {
    int radius;

    [[nodiscard]] circle_step_iterator begin() const noexcept { return circle_step_iterator{radius}; }
    [[nodiscard]] static euler::dda::dda_sentinel end() noexcept { return {}; }
};

/// oldskewlish's steps of a circle of @p radius.
[[nodiscard]] inline circle_step_range oldskewlish_circle_steps(int radius) noexcept {
    return {radius};
}

/// The four mirrorings of (@p x, @p y) about (@p xc, @p yc): plot(x, y) at each, left and right
/// of the row below, then of the row above.
template <class Plot>
void plot_mirrored(int xc, int yc, int x, int y, Plot&& plot) {
    plot(xc - x, yc + y);
    plot(xc + x, yc + y);
    plot(xc - x, yc - y);
    plot(xc + x, yc - y);
}

/// The rows @p yc + @p y and @p yc - @p y, from @p xc - @p x to @p xc + @p x, clipped to a
/// screen of @p width by @p height: row(left, y, length) for each that is on it, the row below
/// first. A row at y 0 is given twice.
template <class Row>
void fill_mirrored_rows(int xc, int yc, int x, int y, int width, int height, Row&& row) {
    const int left = std::max(xc - x, 0);
    const int right = std::min(xc + x, width - 1);
    const int length = right - left + 1;
    if (length <= 0) {
        return;
    }
    if (yc + y >= 0 && yc + y < height) {
        row(left, yc + y, length);
    }
    if (yc - y >= 0 && yc - y < height) {
        row(left, yc - y, length);
    }
}

} // namespace demoscene
