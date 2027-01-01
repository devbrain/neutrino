#include "polygon_fills.hh"
#include "../runtime/x86_conversion.hh"

#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace demoscene::polygon_fills {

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
        row.p1.screen.x = static_cast <float>(width);
        row.p2.screen.x = 0;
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
    if (p2.screen.y < p1.screen.y) {
        std::swap(p1, p2);
    }
    const float ydiff = (p2.screen.y - p1.screen.y) != 0 ? p2.screen.y - p1.screen.y : 1;
    const float dx = (p2.screen.x - p1.screen.x) / ydiff;
    const float dc = (p2.color - p1.color) / ydiff;
    const euler::vec2f duv = (p2.uv - p1.uv) / ydiff;
    const euler::vec2f denvironment = (p2.environment - p1.environment) / ydiff;
    const euler::vec3f dnormal = (p2.normal - p1.normal) / ydiff;
    polygon_point at = p1;
    walk(p1.screen.y, p2.screen.y, static_cast <int>(span.size()),
         [&at, span](int y) {
             edge_span& row = span[static_cast <std::size_t>(y)];
             // A row's ends keep the edge's values; their y is not read
             if (at.screen.x < row.p1.screen.x) {
                 row.p1 = at;
             }
             if (at.screen.x > row.p2.screen.x) {
                 row.p2 = at;
             }
         },
         [&](float times) {
              at.screen.x += dx * times;
              at.color += dc * times;
              at.uv += duv * times;
              at.environment += denvironment * times;
              at.normal += dnormal * times;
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

/// The row's width, the right end's x less the left's, or 1 where it has none: what the values'
/// steps across it are over.
[[nodiscard]] float row_width(const edge_span& row) {
    return (row.p2.screen.x - row.p1.screen.x) != 0 ? row.p2.screen.x - row.p1.screen.x : 1;
}

/// CLAMP256: @p n held to 0 .. 255, the rest truncated; no number is the lowest int.
[[nodiscard]] int clamp256(float n) noexcept {
    return x86_clamp(n, 0, 255);
}

/// CLAMP128: @p n held to 0 .. 127, the rest truncated; no number is the lowest int.
[[nodiscard]] int clamp128(float n) noexcept {
    return x86_clamp(n, 0, 127);
}

/// The 256x256 @p map's pixel at (u, v) = @p at, each held to 0 .. 255 and truncated, at RETRO's
/// index v · 256 + u in 32 unsigned bits: a coordinate of no number is 2^31 there, so a row of
/// no number wraps to row 0 and a column of no number is past the map.
/// @throws std::out_of_range for an index past the map, which RETRO reads outside its own.
[[nodiscard]] std::uint8_t texel(std::span <const std::uint8_t> map, const euler::point2f& at) {
    const unsigned index = static_cast <unsigned>(clamp256(at.y)) * 256u + static_cast <unsigned>(clamp256(at.x));
    if (index >= map.size()) {
        throw std::out_of_range("polygon_fills: a map coordinate of no number, past the map");
    }
    return map[index];
}

/// The shade table's colour for @p texel at @p shade.
[[nodiscard]] std::uint8_t shaded(std::span <const std::uint8_t> shade_table, int texel, int shade) {
    const long long at = static_cast <long long>(texel) * 128 + shade;
    if (at < 0 || static_cast <unsigned long long>(at) >= shade_table.size()) {
        throw std::out_of_range("polygon_fills: a texel and a shade past the shade table");
    }
    return shade_table[static_cast <std::size_t>(at)];
}

/// Environment coordinates moved by a bump map's slope: each 0 .. 255, or the lowest int for no
/// number, where RETRO's bump fills draw 0.
struct bumped_point {
    int e;
    int w;

    [[nodiscard]] bool on_map() const noexcept { return e >= 0 && w >= 0; }
    [[nodiscard]] std::size_t at() const noexcept { return static_cast <std::size_t>(w * 256 + e); }
};
/// The environment coordinates @p at's, moved by the slope of the 256x256 @p bump_map at its
/// texture coordinates, a step @p along either way along the row and @p down either way down
/// the polygon, each held to 0 .. 255 and truncated. The bump map is read at RETRO's index
/// u + v · 256 in ints that wrap as x86's do.
/// @throws std::out_of_range for an index outside the bump map, from a texture coordinate of no
///         number, where RETRO reads outside its own.
[[nodiscard]] bumped_point bumped(std::span <const std::uint8_t> bump_map, const polygon_point& at,
                                  const euler::vec2f& along, const euler::vec2f& down) {
    const auto height = [bump_map](const euler::point2f& uv) -> int {
        const int index = x86_sum(clamp256(uv.x), x86_product(clamp256(uv.y), 256));
        if (index < 0 || static_cast <std::size_t>(index) >= bump_map.size()) {
            throw std::out_of_range("polygon_fills: a texture coordinate of no number, outside the bump map");
        }
        return bump_map[static_cast <std::size_t>(index)];
    };
    const int across = height(at.uv + along) - height(at.uv - along);
    const int downwards = height(at.uv + down) - height(at.uv - down);
    return bumped_point{.e = clamp256(static_cast <float>(across) + at.environment.x),
                        .w = clamp256(static_cast <float>(downwards) + at.environment.y)};
}

/// The polygon's height in whole rows, as the bump fills step down it: the truncated row of its
/// lowest corner, or 0 where that is above the screen, less that of its highest, or @p rows
/// where that is below it, in ints that wrap as x86's do; 1 where the two are the same.
[[nodiscard]] float bump_height(std::span <const polygon_point> vertices, int rows) noexcept {
    int ymin = rows;
    int ymax = 0;
    for (const polygon_point& p : vertices) {
        ymin = p.screen.y < static_cast <float>(ymin) ? x86_int(p.screen.y) : ymin;
        ymax = p.screen.y > static_cast <float>(ymax) ? x86_int(p.screen.y) : ymax;
    }
    const int height = x86_difference(ymax, ymin);
    return height != 0 ? static_cast <float>(height) : 1.0f;
}

/// The pixel at @p x of row @p y, x on the screen.
[[nodiscard]] std::uint8_t& pixel(std::span <std::uint8_t> buffer, std::size_t y, int x) noexcept {
    return buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)];
}

/// A row of the polygon as a fill reads it: its ends as its edges gave them, and the steps
/// across it of their values, each the right end's less the left's over the row's width.
struct polygon_row {
    const edge_span& ends;
    float dc;
    euler::vec2f duv;
    euler::vec2f denvironment;
    euler::vec3f dnormal;
};

/**
 * RETRO's fills' one loop: the polygon with corners @p vertices scanned into its rows, and each
 * row whose left end is not right of its right one walked from that end to the pixel before the
 * other, @p shade(pixel, at, row) at each pixel on the screen, at the left end's values stepped
 * across the row. A row whose ends cross has nothing on it to fill.
 */
template <typename Shade>
void fill_rows(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices, Shade&& shade) {
    const std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        const edge_span& ends = span[y];
        if (ends.p1.screen.x > ends.p2.screen.x) {
            continue;
        }
        const float xdiff = row_width(ends);
        const polygon_row row{ends,
                              (ends.p2.color - ends.p1.color) / xdiff,
                              (ends.p2.uv - ends.p1.uv) / xdiff,
                              (ends.p2.environment - ends.p1.environment) / xdiff,
                              (ends.p2.normal - ends.p1.normal) / xdiff};
        polygon_point at = ends.p1;
        walk(ends.p1.screen.x, ends.p2.screen.x, width,
             [&](int x) {
                 shade(pixel(buffer, y, x), static_cast <const polygon_point&>(at), row);
             },
             [&](float times) {
                 at.color += row.dc * times;
                 at.uv += row.duv * times;
                 at.environment += row.denvironment * times;
                 at.normal += row.dnormal * times;
             });
    }
}

} // namespace

void check_map_256(std::span <const std::uint8_t> map, std::string_view what) {
    if (map.size() != 256 * 256) {
        throw std::invalid_argument(std::string(what) + ": a map of other than 256x256 pixels");
    }
}

void draw_flat_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                       std::uint8_t color) {
    fill_rows(buffer, vertices, [color](std::uint8_t& pixel, const polygon_point&, const polygon_row&) {
        pixel = color;
    });
}

void draw_textured_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                           std::span <const std::uint8_t> texture) {
    check_map_256(texture, "draw_textured_polygon");
    fill_rows(buffer, vertices, [texture](std::uint8_t& pixel, const polygon_point& at, const polygon_row&) {
        pixel = texel(texture, at.uv);
    });
}

void draw_gouraud_textured_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                   std::span <const std::uint8_t> texture, int texture_width) {
    if (texture_width <= 0 || texture.size() < static_cast <std::size_t>(texture_width)) {
        throw std::invalid_argument("draw_gouraud_textured_polygon: a texture of no row");
    }
    const auto columns = static_cast <unsigned>(texture_width);
    const auto rows = static_cast <unsigned>(texture.size() / columns);
    const auto held = [](float n, unsigned size) {
        if (std::isnan(n)) {
            throw std::out_of_range("draw_gouraud_textured_polygon: a texture coordinate of no number");
        }
        return static_cast <unsigned>(x86_clamp(n, 0, static_cast <int>(size - 1)));
    };
    fill_rows(buffer, vertices, [&](std::uint8_t& pixel, const polygon_point& at, const polygon_row&) {
        const std::uint8_t texel = texture[held(at.uv.y, rows) * columns + held(at.uv.x, columns)];
        pixel = static_cast <std::uint8_t>(texel + x86_int(at.color));
    });
}

void draw_glenz_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        std::uint8_t color) {
    fill_rows(buffer, vertices, [color](std::uint8_t& pixel, const polygon_point&, const polygon_row&) {
        pixel = static_cast <std::uint8_t>(pixel + color);
    });
}

void draw_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices) {
    fill_rows(buffer, vertices, [](std::uint8_t& pixel, const polygon_point& at, const polygon_row&) {
        pixel = static_cast <std::uint8_t>(x86_int(at.color));
    });
}

void draw_phong_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        const light_point& light) {
    const int cmin = light.base_color;
    const int cmax = light.base_color + light.shade_count;
    fill_rows(buffer, vertices, [&light, cmin, cmax](std::uint8_t& pixel, const polygon_point& n, const polygon_row&) {
        const float angle = euler::dot(n.normal, light.direction) / (euler::length(n.normal) * light.length);
        const int color = x86_int(static_cast <float>(light.base_color) +
                                  static_cast <float>(light.shade_count) * angle);
        pixel = static_cast <std::uint8_t>(euler::clamp(color, cmin, cmax - 1));
    });
}

void draw_textured_shaded_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                  std::span <const std::uint8_t> texture, std::span <const std::uint8_t> shade_table) {
    check_map_256(texture, "draw_textured_shaded_polygon");
    fill_rows(buffer, vertices, [texture, shade_table](std::uint8_t& pixel, const polygon_point& at,
                                                       const polygon_row&) {
        const int t = clamp128(texel(texture, at.uv));
        pixel = shaded(shade_table, t, x86_int(at.color));
    });
}

void draw_textured_environment_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                       std::span <const std::uint8_t> texture,
                                       std::span <const std::uint8_t> environment_map,
                                       std::span <const std::uint8_t> shade_table, std::uint8_t shade) {
    check_map_256(texture, "draw_textured_environment_polygon");
    if (!environment_map.empty()) {
        check_map_256(environment_map, "draw_textured_environment_polygon");
    }
    fill_rows(buffer, vertices, [&](std::uint8_t& pixel, const polygon_point& at, const polygon_row&) {
        const int t = clamp128(texel(texture, at.uv));
        const int s = environment_map.empty() ? shade : clamp128(texel(environment_map, at.environment));
        pixel = shaded(shade_table, t, s);
    });
}

void draw_textured_environment_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                            std::span <const std::uint8_t> texture,
                                            std::span <const std::uint8_t> environment_map,
                                            std::span <const std::uint8_t> bump_map,
                                            std::span <const std::uint8_t> shade_table, std::uint8_t shade) {
    check_map_256(texture, "draw_textured_environment_bump_polygon");
    check_map_256(bump_map, "draw_textured_environment_bump_polygon");
    if (!environment_map.empty()) {
        check_map_256(environment_map, "draw_textured_environment_bump_polygon");
    }
    const float ydiff = bump_height(vertices, static_cast <int>(buffer.size() / static_cast <std::size_t>(width)));
    fill_rows(buffer, vertices, [&](std::uint8_t& pixel, const polygon_point& at, const polygon_row& row) {
        const bumped_point b = bumped(bump_map, at, row.duv, (row.ends.p2.uv - row.ends.p1.uv) / ydiff);
        if (!b.on_map()) {
            pixel = 0;
            return;
        }
        const int t = clamp128(texel(texture, at.uv));
        const int s = environment_map.empty() ? shade : clamp128(environment_map[b.at()]);
        pixel = shaded(shade_table, t, s);
    });
}

void draw_environment_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                              std::span <const std::uint8_t> environment_map) {
    check_map_256(environment_map, "draw_environment_polygon");
    fill_rows(buffer, vertices, [environment_map](std::uint8_t& pixel, const polygon_point& at, const polygon_row&) {
        pixel = texel(environment_map, at.environment);
    });
}

void draw_environment_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                   std::span <const std::uint8_t> environment_map,
                                   std::span <const std::uint8_t> bump_map) {
    check_map_256(environment_map, "draw_environment_bump_polygon");
    check_map_256(bump_map, "draw_environment_bump_polygon");
    const float ydiff = bump_height(vertices, static_cast <int>(buffer.size() / static_cast <std::size_t>(width)));
    fill_rows(buffer, vertices, [&](std::uint8_t& pixel, const polygon_point& at, const polygon_row& row) {
        const bumped_point b = bumped(bump_map, at, row.duv, (row.ends.p2.uv - row.ends.p1.uv) / ydiff);
        pixel = b.on_map() ? environment_map[b.at()] : std::uint8_t{0};
    });
}

} // namespace demoscene::polygon_fills
