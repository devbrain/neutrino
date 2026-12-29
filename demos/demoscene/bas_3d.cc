#include "bas_3d.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace demoscene::bas_3d {

namespace {

// The screen's edges for polygon: u_vga's u_minx, u_maxx, u_miny and u_maxy
constexpr int minx = 1;
constexpr int maxx = 319;
constexpr int miny = 1;
constexpr int maxy = 199;

} // namespace

void polygon(std::span <std::uint8_t> dst, int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4,
             int xo, int yo, std::uint8_t c) {
    const std::array <int, 4> xs{x1 + xo, x2 + xo, x3 + xo, x4 + xo};
    const std::array <int, 4> ys{y1 + yo, y2 + yo, y3 + yo, y4 + yo};
    const int ly = std::max(std::ranges::min(ys), miny);
    const int gy = std::min(std::ranges::max(ys), maxy);
    if (ly > maxy || gy < miny) {
        return;
    }
    std::array <std::array <int, 2>, maxy + 1> ends{};
    const auto set_end = [&ends](int row, int side, int x) {
        ends[static_cast <std::size_t>(row)][static_cast <std::size_t>(side)] = std::clamp(x, minx, maxx);
    };
    for (std::size_t e = 0; e < 4; ++e) {
        const int xa = xs[e];
        const int ya = ys[e];
        const int xb = xs[(e + 1) % 4];
        const int yb = ys[(e + 1) % 4];
        const int side = ya < yb ? 1 : 0;
        if (ya != yb) {
            const int step = side * 2 - 1;
            for (int row = ya; row != yb + step; row += step) {
                if (row >= ly && row <= gy) {
                    set_end(row, side, (xb - xa) * (row - ya) / (yb - ya) + xa);
                }
            }
        } else if (ya >= ly && ya <= gy) {
            set_end(ya, side, xa);
        }
    }
    for (int row = ly; row <= gy; ++row) {
        const auto& [xb, xe] = ends[static_cast <std::size_t>(row)];
        if (xb == 0 || xe == 0) {
            continue;
        }
        const auto line = dst.subspan(static_cast <std::size_t>(row) * 320);
        std::fill(line.begin() + std::min(xb, xe) - 1, line.begin() + std::max(xb, xe) + 1, c);
    }
}

void vga_line(std::span <std::uint8_t> dst, int x1, int y1, int x2, int y2, std::uint8_t c) {
    auto xa = static_cast <std::uint16_t>(x1);
    auto ya = static_cast <std::uint16_t>(y1);
    auto xb = static_cast <std::uint16_t>(x2);
    auto yb = static_cast <std::uint16_t>(y2);
    if (ya > yb) {
        std::swap(xa, xb);
        std::swap(ya, yb);
    }
    const int dy = yb - ya;
    const auto across = static_cast <std::int16_t>(xb - xa);
    const int dx = across < 0 ? -across : across;
    const int step = across < 0 ? -1 : 1;
    auto at = static_cast <std::uint16_t>(ya * 320 + xa);
    const auto plot = [dst, c](std::uint16_t offset) {
        if (offset < dst.size()) {
            dst[offset] = c;
        }
    };
    const auto move = [&at](int by) { at = static_cast <std::uint16_t>(at + by); };
    if (dy == 0) {
        for (int n = 0; n <= dx; ++n) {
            plot(at);
            move(step);
        }
        return;
    }
    if (dx == 0) {
        for (int n = 0; n <= dy; ++n) {
            plot(at);
            move(320);
        }
        return;
    }
    plot(at);
    if (dx > dy) {
        int e = dx;
        for (int n = 0; n <= dx; ++n) {
            e -= dy + 1;
            plot(at);
            move(step);
            if (e < 0) {
                e += dx;
                move(320);
            }
        }
    } else {
        int e = dy;
        for (int n = 0; n <= dy; ++n) {
            move(320);
            e -= dx + 1;
            plot(at);
            if (e < 0) {
                e += dy;
                move(step);
            }
        }
    }
}

} // namespace demoscene::bas_3d
