#include "bas_3d.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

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

} // namespace demoscene::bas_3d
