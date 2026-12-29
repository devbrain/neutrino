#include "bas_3d.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <array>
#include <span>

namespace demoscene::bas_3d {

namespace {

// The screen's edges for polygon: u_vga's u_minx, u_maxx, u_miny and u_maxy
constexpr int minx = 1;
constexpr int maxx = 319;
constexpr int miny = 1;
constexpr int maxy = 199;

template <typename F>
std::array <int, 256> negated_table(F f) {
    std::array <int, 256> table{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        const double angle = static_cast <double>(i) * std::numbers::pi / 128.0;
        table[i] = static_cast <int>(std::lround(-f(angle) * divd));    // Pascal's round: halves away from 0
    }
    return table;
}

/// The unit's real table of @p f over 255 steps of a turn, 256 entries: entry 255 is a whole turn.
template <typename F>
std::array <double, 256> real_table(F f) {
    std::array <double, 256> table{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        table[i] = f(static_cast <double>(i) * 2 * std::numbers::pi / 255.0);
    }
    return table;
}

void sort(std::span <int> polyz, std::span <int> pind, int l, int r) {
    const auto at = [](std::span <int> v, int i) -> int& { return v[static_cast <std::size_t>(i)]; };
    int i = l;
    int j = r;
    const int x = at(polyz, (l + r) / 2);
    do {
        while (at(polyz, i) < x) {
            ++i;
        }
        while (x < at(polyz, j)) {
            --j;
        }
        if (i <= j) {
            std::swap(at(polyz, i), at(polyz, j));
            std::swap(at(pind, i), at(pind, j));
            ++i;
            --j;
        }
    } while (i <= j);
    if (l < j) {
        sort(polyz, pind, l, j);
    }
    if (i < r) {
        sort(polyz, pind, i, r);
    }
}

} // namespace

const std::array <int, 256>& ctab() {
    static const std::array <int, 256> table = negated_table([](double a) { return std::cos(a); });
    return table;
}

const std::array <int, 256>& stab() {
    static const std::array <int, 256> table = negated_table([](double a) { return std::sin(a); });
    return table;
}

void rotate(int& x, int& y, int& z, std::uint8_t dx, std::uint8_t dy, std::uint8_t dz) {
    const auto& c = ctab();
    const auto& s = stab();
    const int i = (c[dy] * x - s[dy] * z) / divd;
    const int j = (c[dz] * y - s[dz] * i) / divd;
    const int k = (c[dy] * z + s[dy] * x) / divd;
    x = (c[dz] * i + s[dz] * y) / divd;
    y = (c[dx] * j + s[dx] * k) / divd;
    z = (c[dx] * k - s[dx] * j) / divd;
}

void rrotate(double& x, double& y, double& z, std::uint8_t dx, std::uint8_t dy, std::uint8_t dz) {
    static const std::array <double, 256> c = real_table([](double a) { return std::cos(a); });
    static const std::array <double, 256> s = real_table([](double a) { return std::sin(a); });
    const double i = c[dy] * x - s[dy] * z;
    const double j = c[dz] * y - s[dz] * i;
    const double k = c[dy] * z + s[dy] * x;
    x = c[dz] * i + s[dz] * y;
    y = c[dx] * j + s[dx] * k;
    z = c[dx] * k - s[dx] * j;
}

void conv3dto2d(int& x, int& y, int ox, int oy, int oz) {
    if (oz == dist) {
        x = -1;
        y = -1;
        return;
    }
    x = ox * dist / (oz - dist);
    y = oy * dist / (oz - dist);
}

void quicksort(std::span <int> polyz, std::span <int> pind) {
    if (!polyz.empty()) {
        sort(polyz, pind, 0, static_cast <int>(polyz.size()) - 1);
    }
}

bool checkfront(int x1, int y1, int x2, int y2, int x3, int y3) {
    return static_cast <std::int16_t>((x3 - x1) * (y2 - y1) - (x2 - x1) * (y3 - y1)) > 0;
}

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
