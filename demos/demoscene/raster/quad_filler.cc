#include "quad_filler.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

namespace demoscene {

namespace {

constexpr int screen_columns = 320;
constexpr int screen_rows = 200;

} // namespace

quad_filler::quad_filler(const quad_fill_rule& rule)
    : m_rule(rule) {
    if (rule.left < 0 || rule.left > rule.right || rule.right >= screen_columns ||
        rule.top < 0 || rule.top > rule.bottom || rule.bottom >= screen_rows) {
        throw std::invalid_argument("quad_filler: ends or rows off a 320x200 screen");
    }
    if (rule.from_left_of_end && rule.left == 0 && !rule.skip_zero_end) {
        throw std::invalid_argument("quad_filler: a fill from left of an end of 0");
    }
}

void quad_filler::fill(std::span <std::uint8_t> screen, const std::array <int, 4>& xs,
                       const std::array <int, 4>& ys, std::uint8_t c) {
    if (screen.size() < static_cast <std::size_t>(screen_columns * screen_rows)) {
        throw std::invalid_argument("quad_filler: a screen of fewer than 320x200 pixels");
    }
    if (m_rule.corners_on_screen) {
        for (std::size_t i = 0; i < 4; ++i) {
            if (xs[i] < 0 || xs[i] >= screen_columns || ys[i] < 0 || ys[i] >= screen_rows) {
                throw std::out_of_range("quad_filler: a corner off the screen");
            }
        }
    }
    if (!m_rule.keep_ends) {
        m_ends = {};
    }
    const int ly = std::max(std::ranges::min(ys), m_rule.top);
    const int gy = std::min(std::ranges::max(ys), m_rule.bottom);
    if (ly > m_rule.bottom || gy < m_rule.top) {
        return;
    }
    const auto set_end = [this](int y, std::size_t side, int x) {
        m_ends[static_cast <std::size_t>(y)][side] = std::clamp(x, m_rule.left, m_rule.right);
    };
    for (std::size_t e = 0; e < 4; ++e) {
        const int xa = xs[e];
        const int ya = ys[e];
        const int xb = xs[(e + 1) % 4];
        const int yb = ys[(e + 1) % 4];
        const std::size_t side = ya < yb ? 1 : 0;
        if (ya != yb) {
            const int step = ya < yb ? 1 : -1;
            for (int y = ya; y != yb + step; y += step) {
                if (y >= ly && y <= gy) {
                    set_end(y, side, (xb - xa) * (y - ya) / (yb - ya) + xa);
                }
            }
        } else if (ya >= ly && ya <= gy) {
            set_end(ya, side, xa);
        }
    }
    for (int y = ly; y <= gy; ++y) {
        const std::array <int, 2>& ends = m_ends[static_cast <std::size_t>(y)];
        const auto [xb, xe] = std::minmax(ends[0], ends[1]);
        if (m_rule.skip_zero_end && xb == 0) {
            continue;
        }
        const auto row = screen.subspan(static_cast <std::size_t>(y) * screen_columns, screen_columns);
        std::fill(row.begin() + (m_rule.from_left_of_end ? xb - 1 : xb), row.begin() + xe + 1, c);
    }
}

} // namespace demoscene
