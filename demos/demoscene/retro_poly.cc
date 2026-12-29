#include "retro_poly.hh"

#include <cmath>
#include <cstddef>
#include <stdexcept>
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
    const float dnx = (p2.nx - p1.nx) / ydiff;
    const float dny = (p2.ny - p1.ny) / ydiff;
    const float dnz = (p2.nz - p1.nz) / ydiff;
    polygon_point at = p1;
    const auto height = static_cast <int>(span.size());
    for (int y = static_cast <int>(p1.y); y < static_cast <int>(p2.y); ++y) {
        if (y >= 0 && y < height) {
            edge_span& row = span[static_cast <std::size_t>(y)];
            // A row's ends keep the edge's values; their y is not read
            if (at.x < row.p1.x) {
                row.p1 = at;
            }
            if (at.x > row.p2.x) {
                row.p2 = at;
            }
        }
        at.x += dx;
        at.c += dc;
        at.u += du;
        at.v += dv;
        at.nx += dnx;
        at.ny += dny;
        at.nz += dnz;
    }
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

} // namespace

void draw_flat_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                       std::uint8_t color) {
    const std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        for (int x = static_cast <int>(span[y].p1.x); x < static_cast <int>(span[y].p2.x); ++x) {
            if (x >= 0 && x < width) {
                buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] = color;
            }
        }
    }
}

void draw_texmap_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                         std::span <const std::uint8_t> texmap) {
    if (texmap.size() != 256 * 256) {
        throw std::invalid_argument("draw_texmap_polygon: a texture of other than 256x256 pixels");
    }
    // CLAMP256
    const auto held = [](float n) { return n < 0 ? 0u : n > 255 ? 255u : static_cast <unsigned>(n); };
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            for (int x = static_cast <int>(row.p1.x); x < static_cast <int>(row.p2.x); ++x) {
                if (x >= 0 && x < width) {
                    buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                        texmap[held(row.p1.v) * 256 + held(row.p1.u)];
                }
                row.p1.u += du;
                row.p1.v += dv;
            }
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
        return n < 0 ? 0u : n > static_cast <float>(size - 1) ? size - 1 : static_cast <unsigned>(n);
    };
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float du = row_step(row, row.p1.u, row.p2.u);
            const float dv = row_step(row, row.p1.v, row.p2.v);
            const float dc = row_step(row, row.p1.c, row.p2.c);
            for (int x = static_cast <int>(row.p1.x); x < static_cast <int>(row.p2.x); ++x) {
                if (x >= 0 && x < width) {
                    const std::uint8_t texel = texture[held(row.p1.v, rows) * columns + held(row.p1.u, columns)];
                    buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                        static_cast <std::uint8_t>(texel + static_cast <int>(row.p1.c));
                }
                row.p1.u += du;
                row.p1.v += dv;
                row.p1.c += dc;
            }
        }
    }
}

void draw_glenz_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        std::uint8_t color) {
    const std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        for (int x = static_cast <int>(span[y].p1.x); x < static_cast <int>(span[y].p2.x); ++x) {
            if (x >= 0 && x < width) {
                std::uint8_t& pixel = buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)];
                pixel = static_cast <std::uint8_t>(pixel + color);
            }
        }
    }
}

void draw_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices) {
    std::vector <edge_span> span = scanned(buffer, vertices);
    for (std::size_t y = 0; y < span.size(); ++y) {
        edge_span& row = span[y];
        if (row.p1.x <= row.p2.x) {
            const float dc = row_step(row, row.p1.c, row.p2.c);
            for (int x = static_cast <int>(row.p1.x); x < static_cast <int>(row.p2.x); ++x) {
                if (x >= 0 && x < width) {
                    buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                        static_cast <std::uint8_t>(static_cast <int>(row.p1.c));
                }
                row.p1.c += dc;
            }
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
            for (int x = static_cast <int>(row.p1.x); x < static_cast <int>(row.p2.x); ++x) {
                if (x >= 0 && x < width) {
                    const float angle = (n.nx * light.nx + n.ny * light.ny + n.nz * light.nz) /
                                        (std::sqrt(n.nx * n.nx + n.ny * n.ny + n.nz * n.nz) * light.nn);
                    const auto color = static_cast <int>(static_cast <float>(light.c) +
                                                         static_cast <float>(light.cintensity) * angle);
                    const int held = color < cmin ? cmin : (color > cmax - 1 ? cmax - 1 : color);
                    buffer[y * static_cast <std::size_t>(width) + static_cast <std::size_t>(x)] =
                        static_cast <std::uint8_t>(held);
                }
                n.nx += dnx;
                n.ny += dny;
                n.nz += dnz;
            }
        }
    }
}

} // namespace demoscene::retro_poly
