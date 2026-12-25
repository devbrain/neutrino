//
// Created by igor on 25/12/2026.
//

#include "video/painter/triangle_raster.hh"

#include <algorithm>
#include <cmath>
#include <utility>

namespace neutrino::detail::drawing {
    namespace {
        // An edge from its upper corner (the left one, on a row) by dx, dy: dy >= 0, and
        // dx >= 0 when dy is 0. Taking it from that corner gives it the same pixels whichever
        // corner it was given from.
        struct edge {
            double x;
            double y;
            double dx;
            double dy;
        };

        [[nodiscard]] edge make_edge(corner_pixel a, corner_pixel b) noexcept {
            if (b.y < a.y || (b.y == a.y && b.x < a.x)) {
                std::swap(a, b);
            }
            return {a.x, a.y, b.x - a.x, b.y - a.y};
        }

        // The columns of @p e's pixels on row @p y, from the leftmost to the rightmost; false
        // when it has none there. Each quotient below is of integers, and its floor or ceiling
        // is exact while they stay under 2^53.
        [[nodiscard]] bool columns(const edge& e, double y, double& left, double& right) noexcept {
            const double k = y - e.y;
            if (k < 0.0 || k > e.dy) {
                return false;
            }
            if (e.dy == 0.0) {
                left = e.x;
                right = e.x + e.dx;
                return true;
            }
            const double n = std::abs(e.dx);
            if (n < e.dy) {
                // Closer to vertical: one pixel a row, the column round(k dx / dy), a tie to the right.
                left = right = e.x + std::floor((2.0 * k * e.dx + e.dy) / (2.0 * e.dy));
                return true;
            }
            // Closer to horizontal: column i of 0..n from the upper corner is on row
            // round(i dy / n), a tie downwards; the columns on row k are a run.
            const double first = std::max(0.0, std::ceil((2.0 * k - 1.0) * n / (2.0 * e.dy)));
            const double last = std::min(n, std::ceil((2.0 * k + 1.0) * n / (2.0 * e.dy)) - 1.0);
            const double step = e.dx < 0.0 ? -1.0 : 1.0;
            left = std::min(e.x + step * first, e.x + step * last);
            right = std::max(e.x + step * first, e.x + step * last);
            return true;
        }

        // Adds the run of row @p y from @p left to @p right, within the columns of @p bounds.
        void add_run(std::vector <pixel_run>& out, int y, double left, double right, const rect& bounds) {
            const double from = std::max(left, static_cast <double>(bounds.x));
            const double to = std::min(right, static_cast <double>(bounds.x) + static_cast <double>(bounds.w) - 1.0);
            if (from <= to) {
                out.push_back({y, static_cast <int>(from), static_cast <int>(to)});
            }
        }
    }

    void triangle_runs(const std::array <corner_pixel, 3>& corners, triangle_part part, const rect& bounds,
                       std::vector <pixel_run>& out) {
        out.clear();
        if (bounds.w <= 0 || bounds.h <= 0) {
            return;
        }
        const std::array <edge, 3> edges{make_edge(corners[0], corners[1]), make_edge(corners[1], corners[2]),
                                         make_edge(corners[2], corners[0])};
        const double top = std::min({corners[0].y, corners[1].y, corners[2].y});
        const double bottom = std::max({corners[0].y, corners[1].y, corners[2].y});
        const double first_row = std::max(top, static_cast <double>(bounds.y));
        const double last_row = std::min(bottom, static_cast <double>(bounds.y) + static_cast <double>(bounds.h) - 1.0);
        if (first_row > last_row) {
            return;
        }
        // Both within the rows of bounds, so both are ints.
        const int from = static_cast <int>(first_row);
        const int to = static_cast <int>(last_row);
        for (int y = from; y <= to; ++y) {
            std::array <std::pair <double, double>, 3> spans{};
            std::size_t count = 0;
            for (const edge& e : edges) {
                double left = 0.0;
                double right = 0.0;
                if (columns(e, static_cast <double>(y), left, right)) {
                    spans[count++] = {left, right};
                }
            }
            if (count == 0) {
                continue;
            }
            std::sort(spans.begin(), spans.begin() + static_cast <std::ptrdiff_t>(count));
            if (part == triangle_part::fill) {
                double right = spans[0].second;
                for (std::size_t i = 1; i < count; ++i) {
                    right = std::max(right, spans[i].second);
                }
                add_run(out, y, spans[0].first, right, bounds);
                continue;
            }
            // The outline: the edges' runs on this row, those that overlap or touch made one.
            std::pair <double, double> run = spans[0];
            for (std::size_t i = 1; i < count; ++i) {
                if (spans[i].first <= run.second + 1.0) {
                    run.second = std::max(run.second, spans[i].second);
                } else {
                    add_run(out, y, run.first, run.second, bounds);
                    run = spans[i];
                }
            }
            add_run(out, y, run.first, run.second, bounds);
        }
    }
}
