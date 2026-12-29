#include "retro_poly.hh"
#include "x86_conversion.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace demoscene::retro_poly {

namespace {

/// EdgeSpan: a row's left and right ends, as its edges gave them.
struct edge_span {
    polygon_point p1;
    polygon_point p2;
};

/// The rows of the screen in @p buffer, as RETRO's fills set them up: each left end at the
/// screen's width, each right one at 0, so that a row no edge reaches has none.
std::vector <edge_span> empty_rows(std::span <const std::uint8_t> buffer) {
    std::vector <edge_span> span(buffer.size() / static_cast <std::size_t>(width));
    for (edge_span& row : span) {
        row.p1.x = static_cast <float>(width);
        row.p2.x = 0;
    }
    return span;
}

/// How far before the screen a walk along an edge or a row takes its steps one by one, as
/// RETRO's loops take them. A corner by the eye's plane projects millions of pixels away, or to
/// the lowest int, and RETRO walks every step to it, seconds a frame; the steps before this
/// many are taken at once, each value moved by its step times their count, so such a polygon's
/// rows can differ from RETRO's. A corner 12 screens' widths away is still walked step by step.
constexpr int walk_limit = 4096;

/**
 * RETRO's loop from @p from up to @p to, both truncated as x86 truncates them: @p visit(i) for
 * each i from 0 to @p count - 1, the screen's rows or columns, and @p step(1) after each i, the
 * values stepping on. It ends at @p count, past which nothing is visited, and does nothing
 * where it ends at 0 or before; the steps before -walk_limit are one @p step(n).
 */
template <typename Visit, typename Step>
void walk(float from, float to, int count, Visit&& visit, Step&& step) {
    const int end = std::min(x86_int(to), count);
    if (end <= 0) {
        return;
    }
    int i = x86_int(from);
    if (i < -walk_limit) {
        step(static_cast <float>(-static_cast <long long>(i) - walk_limit));
        i = -walk_limit;
    }
    for (; i < end; ++i) {
        if (i >= 0) {
            visit(i);
        }
        step(1.0f);
    }
}

/// RETRO_ScanEdge: the edge from @p p1 to @p p2 into the rows of @p span.
void scan_edge(polygon_point p1, polygon_point p2, std::span <edge_span> span) {
    if (p2.y < p1.y) {
        std::swap(p1, p2);
    }
    const float ydiff = (p2.y - p1.y) != 0 ? p2.y - p1.y : 1;
    const float dx = (p2.x - p1.x) / ydiff;
    const float dc = (p2.c - p1.c) / ydiff;
    const float du = (p2.u - p1.u) / ydiff;
    const float dv = (p2.v - p1.v) / ydiff;
    const float de = (p2.e - p1.e) / ydiff;
    const float dw = (p2.w - p1.w) / ydiff;
    const float dnx = (p2.nx - p1.nx) / ydiff;
    const float dny = (p2.ny - p1.ny) / ydiff;
    const float dnz = (p2.nz - p1.nz) / ydiff;
    polygon_point at = p1;
    walk(p1.y, p2.y, static_cast <int>(span.size()),
         [&at, span](int y) {
             edge_span& row = span[static_cast <std::size_t>(y)];
             // A row's ends keep the edge's values; their y is not read
             if (at.x < row.p1.x) {
                 row.p1 = at;
             }
             if (at.x > row.p2.x) {
                 row.p2 = at;
             }
         },
         [&](float times) {
              at.x += dx * times;
              at.c += dc * times;
              at.u += du * times;
              at.v += dv * times;
              at.e += de * times;
              at.w += dw * times;
              at.nx += dnx * times;
              at.ny += dny * times;
              at.nz += dnz * times;
         });
}

/// The rows of the polygon with corners @p vertices, its edges scanned in their order.
std::vector <edge_span> scanned(std::span <const std::uint8_t> buffer, std::span <const polygon_point> vertices) {
    std::vector <edge_span> span = empty_rows(buffer);
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        scan_edge(vertices[i], vertices[(i + 1) % vertices.size()], span);
    }
    return span;
}

/// The step across a row of a value from its left end's @p left to its right end's @p right:
/// over the row's width, or over 1 where it has none.
[[nodiscard]] float row_step(const edge_span& row, float left, float right) {
    const float xdiff = (row.p2.x - row.p1.x) != 0 ? row.p2.x - row.p1.x : 1;
    return (right - left) / xdiff;
}


/// The library's 256x256 maps: a texture, an environment map or a bump map.
void check_map(std::span <const std::uint8_t> map, const char* fill) {
    if (map.size() != 256 * 256) {
        throw std::invalid_argument(std::string(fill) + ": a map of other than 256x256 pixels");
    }
}

/// CLAMP256: @p n held to 0 .. 255, the rest truncated; no number is the lowest int.
[[nodiscard]] int clamp256(float n) noexcept {
    return n < 0 ? 0 : n > 255 ? 255 : x86_int(n);
}

/// CLAMP128: @p n held to 0 .. 127, the rest truncated; no number is the lowest int.
[[nodiscard]] int clamp128(float n) noexcept {
    return n < 0 ? 0 : n > 127 ? 127 : x86_int(n);
}

/// The 256x256 @p map's pixel at (@p u, @p v), each held to 0 .. 255 and truncated, at RETRO's
/// index v · 256 + u in 32 unsigned bits: a coordinate of no number is 2^31 there, so a row of
/// no number wraps to row 0 and a column of no number is past the map.
/// @throws std::out_of_range for an index past the map, which RETRO reads outside its own.
[[nodiscard]] std::uint8_t texel(std::span <const std::uint8_t> map, float u, float v) {
    const unsigned index = static_cast <unsigned>(clamp256(v)) * 256u + static_cast <unsigned>(clamp256(u));
    if (index >= map.size()) {
        throw std::out_of_range("retro_poly: a map coordinate of no number, past the map");
    }
    return map[index];
}

/// The shade table's colour for @p texel at @p shade.
[[nodiscard]] std::uint8_t shaded(std::span <const std::uint8_t> shadetable, int texel, int shade) {
    const long long at = static_cast <long long>(texel) * 128 + shade;
    if (at < 0 || static_cast <unsigned long long>(at) >= shadetable.size()) {
        throw std::out_of_range("retro_poly: a texel and a shade past the shade table");
    }
    return shadetable[static_cast <std::size_t>(at)];
}

/// Environment coordinates moved by a bump map's slope: each 0 .. 255, or the lowest int for no
/// number, where RETRO's bump fills draw 0.
struct bumped_point {
    int e;
    int w;

    [[nodiscard]] bool on_map() const noexcept { return e >= 0 && w >= 0; }
    [[nodiscard]] std::size_t at() const noexcept { return static_cast <std::size_t>(w * 256 + e); }
};
/// The environment coordinates @p at's (e, w), moved by the slope of the 256x256 @p bumpmap at
/// its texture coordinates, a step (@p dudx, @p dvdx) either way along the row and (@p dudy,
/// @p dvdy) down the polygon, each held to 0 .. 255 and truncated. The bump map is read at
/// RETRO's index u + v · 256 in ints that wrap as x86's do.
/// @throws std::out_of_range for an index outside the bump map, from a texture coordinate of no
///         number, where RETRO reads outside its own.
[[nodiscard]] bumped_point bumped(std::span <const std::uint8_t> bumpmap, const polygon_point& at, float dudx,
                                  float dvdx, float dudy, float dvdy) {
    const auto height = [bumpmap](float u, float v) -> int {
        const int index = x86_sum(clamp256(u), x86_product(clamp256(v), 256));
        if (index < 0 || static_cast <std::size_t>(index) >= bumpmap.size()) {
            throw std::out_of_range("retro_poly: a texture coordinate of no number, outside the bump map");
        }
        return bumpmap[static_cast <std::size_t>(index)];
    };
    const int across = height(at.u + dudx, at.v + dvdx) - height(at.u - dudx, at.v - dvdx);
    const int down = height(at.u + dudy, at.v + dvdy) - height(at.u - dudy, at.v - dvdy);
    return bumped_point{.e = clamp256(static_cast <float>(across) + at.e),
                        .w = clamp256(static_cast <float>(down) + at.w)};
}

/// The polygon's height in whole rows, as the bump fills step down it: the truncated row of its
/// lowest corner, or 0 where that is above the screen, less that of its highest, or @p rows
/// where that is below it, in ints that wrap as x86's do; 1 where the two are the same.
[[nodiscard]] float bump_height(std::span <const polygon_point> vertices, int rows) noexcept {
    int ymin = rows;
    int ymax = 0;
    for (const polygon_point& p : vertices) {
        ymin = p.y < static_cast <float>(ymin) ? x86_int(p.y) : ymin;
        ymax = p.y > static_cast <float>(ymax) ? x86_int(p.y) : ymax;
    }
    const int height = x86_difference(ymax, ymin);
    return height != 0 ? static_cast <float>(height) : 1.0f;
}

/// The pixel at @p x of row @p y, x on the screen.
[[nodiscard]] std::uint8_t& pixel(std::span <std::uint8_t> buffer, std::size_t y, int x) noexcept {
    return buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)];
}

} // namespace

void draw_flat_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                       std::uint8_t color) {
    const std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        walk(span[y].p1.x, span[y].p2.x, width,
             [&](int x) {
                 buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] = color;
             },
             [](float) {});
    }
}

void draw_texmap_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                         std::span <const std::uint8_t> texmap) {
    check_map(texmap, "draw_texmap_polygon");
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                         texel(texmap, row.p1.u, row.p1.v);
                 },
                 [&](float times) {
                     row.p1.u += du * times;
                     row.p1.v += dv * times;
                 });
        }
    }
}

void draw_gouraud_texture_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                  std::span <const std::uint8_t> texture, int texture_width) {
    if (texture_width <= 0 || texture.size() < static_cast <std::size_t>(texture_width)) {
        throw std::invalid_argument("draw_gouraud_texture_polygon: a texture of no row");
    }
    const auto columns = static_cast <unsigned>(texture_width);
    const auto rows = static_cast <unsigned>(texture.size() / columns);
    const auto held = [](float n, unsigned size) {
        if (std::isnan(n)) {
            throw std::out_of_range("draw_gouraud_texture_polygon: a texture coordinate of no number");
        }
        return n < 0 ? 0u : n > static_cast <float>(size - 1) ? size - 1 : static_cast <unsigned>(n);
    };
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            const float dc = row_step(row, row.p1.c, row.p2.c);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const std::uint8_t texel = texture[held(row.p1.v, rows) * columns + held(row.p1.u, columns)];
                     buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                         static_cast <std::uint8_t>(texel + x86_int(row.p1.c));
                 },
                 [&](float times) {
                     row.p1.u += du * times;
                     row.p1.v += dv * times;
                     row.p1.c += dc * times;
                 });
        }
    }
}

void draw_glenz_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        std::uint8_t color) {
    const std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        walk(span[y].p1.x, span[y].p2.x, width,
             [&](int x) {
                 std::uint8_t& pixel = buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)];
                 pixel = static_cast <std::uint8_t>(pixel + color);
             },
             [](float) {});
    }
}

void draw_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices) {
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float dc = row_step(row, row.p1.c, row.p2.c);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                         static_cast <std::uint8_t>(x86_int(row.p1.c));
                 },
                 [&](float times) {
                     row.p1.c += dc * times;
                 });
        }
    }
}

void draw_phong_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        const light_point& light) {
    std::vector <edge_span> span = scanned(buffer, vertices);
    const int cmin = light.c;
    const int cmax = light.c + light.cintensity;
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float dnx = row_step(row, row.p1.nx, row.p2.nx);
            const float dny = row_step(row, row.p1.ny, row.p2.ny);
            const float dnz = row_step(row, row.p1.nz, row.p2.nz);
            polygon_point& n = row.p1;
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const float angle = (n.nx * light.nx + n.ny * light.ny + n.nz * light.nz) /
                                         (std::sqrt(n.nx * n.nx + n.ny * n.ny + n.nz * n.nz) * light.nn);
                     const int color = x86_int(static_cast <float>(light.c) +
                                               static_cast <float>(light.cintensity) * angle);
                     const int held = color < cmin ? cmin : (color > cmax - 1 ? cmax - 1 : color);
                     buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                         static_cast <std::uint8_t>(held);
                 },
                 [&](float times) {
                     n.nx += dnx * times;
                     n.ny += dny * times;
                     n.nz += dnz * times;
                 });
        }
    }
}


void draw_texmap_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                 std::span <const std::uint8_t> texmap, std::span <const std::uint8_t> shadetable) {
    check_map(texmap, "draw_texmap_gouraud_polygon");
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            const float dc = row_step(row, row.p1.c, row.p2.c);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const int t = clamp128(texel(texmap, row.p1.u, row.p1.v));
                     pixel(buffer, y, x) = shaded(shadetable, t, x86_int(row.p1.c));
                 },
                 [&](float times) {
                     row.p1.u += du * times;
                     row.p1.v += dv * times;
                     row.p1.c += dc * times;
                 });
        }
    }
}

void draw_texmap_envmap_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                std::span <const std::uint8_t> texmap, std::span <const std::uint8_t> envmap,
                                std::span <const std::uint8_t> shadetable, std::uint8_t shade) {
    check_map(texmap, "draw_texmap_envmap_polygon");
    if (!envmap.empty()) {
        check_map(envmap, "draw_texmap_envmap_polygon");
    }
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            const float de = row_step(row, row.p1.e, row.p2.e);
            const float dw = row_step(row, row.p1.w, row.p2.w);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const int t = clamp128(texel(texmap, row.p1.u, row.p1.v));
                     if (!envmap.empty()) {
                         shade = static_cast <std::uint8_t>(clamp128(texel(envmap, row.p1.e, row.p1.w)));
                     }
                     pixel(buffer, y, x) = shaded(shadetable, t, shade);
                 },
                 [&](float times) {
                     row.p1.u += du * times;
                     row.p1.v += dv * times;
                     row.p1.e += de * times;
                     row.p1.w += dw * times;
                 });
        }
    }
}

void draw_texmap_envmap_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                     std::span <const std::uint8_t> texmap, std::span <const std::uint8_t> envmap,
                                     std::span <const std::uint8_t> bumpmap,
                                     std::span <const std::uint8_t> shadetable, std::uint8_t shade) {
    check_map(texmap, "draw_texmap_envmap_bump_polygon");
    check_map(bumpmap, "draw_texmap_envmap_bump_polygon");
    if (!envmap.empty()) {
        check_map(envmap, "draw_texmap_envmap_bump_polygon");
    }
    std::vector <edge_span> span = scanned(buffer, vertices);
    const float ydiff = bump_height(vertices, static_cast <int>(span.size()));
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float dudx = row_step(row, row.p1.u, row.p2.u);
            const float dvdx = row_step(row, row.p1.v, row.p2.v);
            const float dudy = (row.p2.u - row.p1.u) / ydiff;
            const float dvdy = (row.p2.v - row.p1.v) / ydiff;
            const float de = row_step(row, row.p1.e, row.p2.e);
            const float dw = row_step(row, row.p1.w, row.p2.w);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const bumped_point b = bumped(bumpmap, row.p1, dudx, dvdx, dudy, dvdy);
                     if (!b.on_map()) {
                         pixel(buffer, y, x) = 0;
                         return;
                     }
                     const int t = clamp128(texel(texmap, row.p1.u, row.p1.v));
                     if (!envmap.empty()) {
                         shade = static_cast <std::uint8_t>(clamp128(envmap[b.at()]));
                     }
                     pixel(buffer, y, x) = shaded(shadetable, t, shade);
                 },
                 [&](float times) {
                     row.p1.u += dudx * times;
                     row.p1.v += dvdx * times;
                     row.p1.e += de * times;
                     row.p1.w += dw * times;
                 });
        }
    }
}

void draw_envmap_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                         std::span <const std::uint8_t> envmap) {
    check_map(envmap, "draw_envmap_polygon");
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float de = row_step(row, row.p1.e, row.p2.e);
            const float dw = row_step(row, row.p1.w, row.p2.w);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     pixel(buffer, y, x) = texel(envmap, row.p1.e, row.p1.w);
                 },
                 [&](float times) {
                     row.p1.e += de * times;
                     row.p1.w += dw * times;
                 });
        }
    }
}

void draw_envmap_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                              std::span <const std::uint8_t> envmap, std::span <const std::uint8_t> bumpmap) {
    check_map(envmap, "draw_envmap_bump_polygon");
    check_map(bumpmap, "draw_envmap_bump_polygon");
    std::vector <edge_span> span = scanned(buffer, vertices);
    const float ydiff = bump_height(vertices, static_cast <int>(span.size()));
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float dudx = row_step(row, row.p1.u, row.p2.u);
            const float dvdx = row_step(row, row.p1.v, row.p2.v);
            const float dudy = (row.p2.u - row.p1.u) / ydiff;
            const float dvdy = (row.p2.v - row.p1.v) / ydiff;
            const float de = row_step(row, row.p1.e, row.p2.e);
            const float dw = row_step(row, row.p1.w, row.p2.w);
            walk(row.p1.x, row.p2.x, width,
                 [&](int x) {
                     const bumped_point b = bumped(bumpmap, row.p1, dudx, dvdx, dudy, dvdy);
                     pixel(buffer, y, x) = b.on_map() ? envmap[b.at()] : std::uint8_t{0};
                 },
                 [&](float times) {
                     row.p1.u += dudx * times;
                     row.p1.v += dvdx * times;
                     row.p1.e += de * times;
                     row.p1.w += dw * times;
                 });
        }
    }
}

} // namespace demoscene::retro_poly
