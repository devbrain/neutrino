#include "solid_fills.hh"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

namespace {

using row_ends = std::array <std::array <int, 2>, screen_height>;

constexpr int maxx = screen_width - 1;      // the screen's last column
constexpr int maxy = screen_height - 1;     // and its last row

/// Sets the ends of the rows the quadrilateral's edges cross, those of rows @p ly to @p gy, each
/// through @p end (the edge's x on the row in, the end to set out).
template <typename End>
void set_ends(row_ends& ends, const std::array <int, 4>& xs, const std::array <int, 4>& ys, int ly, int gy,
              End end) {
    for (std::size_t e = 0; e < 4; ++e) {
        const int xa = xs[e];
        const int ya = ys[e];
        const int xb = xs[(e + 1) % 4];
        const int yb = ys[(e + 1) % 4];
        const auto side = static_cast <std::size_t>(ya < yb ? 1 : 0);
        if (ya != yb) {
            const int step = ya < yb ? 1 : -1;
            for (int y = ya; y != yb + step; y += step) {
                if (y >= ly && y <= gy) {
                    ends[static_cast <std::size_t>(y)][side] = end((xb - xa) * (y - ya) / (yb - ya) + xa);
                }
            }
        } else if (ya >= ly && ya <= gy) {
            ends[static_cast <std::size_t>(ya)][side] = end(xa);
        }
    }
}

/// Fills row @p y of @p screen from @p xb to @p xe, both included, in colour @p c.
void fill_row(std::span <std::uint8_t> screen, int y, int xb, int xe, std::uint8_t c) {
    const auto row = screen.subspan(static_cast <std::size_t>(y * screen_width), screen_width);
    std::fill(row.begin() + xb, row.begin() + xe + 1, c);
}

} // namespace

void clipped_polygon::fill(std::span <std::uint8_t> screen, std::array <int, 4> xs, std::array <int, 4> ys,
                           std::uint8_t c) {
    const int ly = std::max(std::ranges::min(ys), 0);
    const int gy = std::min(std::ranges::max(ys), maxy);
    if (ly > maxy || gy < 0) {
        return;
    }
    set_ends(m_ends, xs, ys, ly, gy, [](int x) { return std::clamp(x, 0, maxx); });
    for (int y = ly; y <= gy; ++y) {
        const auto [xb, xe] = std::minmax(m_ends[static_cast <std::size_t>(y)][0],
                                          m_ends[static_cast <std::size_t>(y)][1]);
        fill_row(screen, y, xb, xe, c);
    }
}

void unclipped_polygon::fill(std::span <std::uint8_t> screen, std::array <int, 4> xs, std::array <int, 4> ys,
                             std::uint8_t c) {
    for (std::size_t i = 0; i < 4; ++i) {
        if (xs[i] < 0 || xs[i] >= screen_width || ys[i] < 0 || ys[i] >= screen_height) {
            throw std::out_of_range("unclipped_polygon: a corner off the screen");
        }
    }
    const int ly = std::ranges::min(ys);
    const int gy = std::ranges::max(ys);
    set_ends(m_ends, xs, ys, ly, gy, [](int x) { return x; });
    for (int y = ly; y <= gy; ++y) {
        const auto [xb, xe] = std::minmax(m_ends[static_cast <std::size_t>(y)][0],
                                          m_ends[static_cast <std::size_t>(y)][1]);
        if (xb != 0) {
            fill_row(screen, y, xb - 1, xe, c);
        }
    }
}

} // namespace demoscene
