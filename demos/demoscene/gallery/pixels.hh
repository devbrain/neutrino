#pragma once

#include "../raster/lines.hh"
#include "../raster/pixel_passes.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/image/bitmask.hh>

#include <euler/math/basic.hh>

#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>

/**
 * Loops over an effect's pixels: a shader over an area or in blocks, rows of one colour, a column,
 * a copy of an own picture, a pass through an index table, a checkerboard, a dot, a line, a small
 * footprint stamped round a point, a text's mask stamped, and the spans of a triangle; and a
 * picture read with its edges held. The writers take a pixel_grid, a canvas's lock or an
 * effect's own picture through pixel_rows, and write only the pixels on it.
 */
namespace demoscene {

/// Rows of palette entries to write: an indexed canvas's lock, or a pixel_rows.
template <typename G>
concept pixel_grid = requires(const G& grid, int y) {
    { grid.row(y) } -> std::same_as <std::span <std::uint8_t>>;
    { grid.width() } -> std::same_as <int>;
    { grid.height() } -> std::same_as <int>;
};

/// An effect's own picture: its entries packed row after row, @p width a row, with a canvas
/// lock's row(), width() and height().
class pixel_rows {
public:
    /// @throws std::invalid_argument when @p width is not above 0, or the rows are not whole.
    pixel_rows(std::span <std::uint8_t> pixels, int width)
        : m_pixels(pixels), m_width(width), m_height(0) {
        if (width <= 0 || pixels.size() % static_cast <std::size_t>(width) != 0) {
            throw std::invalid_argument("pixel_rows: the pixels are not whole rows of the width");
        }
        m_height = static_cast <int>(pixels.size() / static_cast <std::size_t>(width));
    }

    /// The entries of row @p y. Unchecked: @p y is 0 to height() - 1.
    [[nodiscard]] std::span <std::uint8_t> row(int y) const noexcept {
        return m_pixels.subspan(static_cast <std::size_t>(y) * static_cast <std::size_t>(m_width),
                                static_cast <std::size_t>(m_width));
    }

    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }

private:
    std::span <std::uint8_t> m_pixels;
    int m_width;
    int m_height;
};

/// A pixel's colour from its column and row: a palette entry, or std::nullopt to leave the
/// pixel as it is.
template <typename F>
concept pixel_shader = std::invocable <F&, int, int>
    && (std::same_as <std::invoke_result_t <F&, int, int>, std::uint8_t>
        || std::same_as <std::invoke_result_t <F&, int, int>, std::optional <std::uint8_t>>);

namespace detail {
    template <typename F>
    void shade(std::uint8_t& pixel, F& colour_at, int x, int y) {
        if constexpr (std::same_as <std::invoke_result_t <F&, int, int>, std::uint8_t>) {
            pixel = colour_at(x, y);
        } else if (const std::optional <std::uint8_t> c = colour_at(x, y)) {
            pixel = *c;
        }
    }
}

/// Each pixel of @p area on @p grid takes `colour_at(x, y)`: the rows from the top, each from
/// the left, so a shader that keeps state sees the pixels in reading order.
template <pixel_grid G, pixel_shader F>
void shade_pixels(const G& grid, const neutrino::rect& area, F&& colour_at) {
    const clipped_run <int> xs = clip_run(area.x, area.x + area.w, grid.width());
    const clipped_run <int> ys = clip_run(area.y, area.y + area.h, grid.height());
    for (int y = ys.first; y < ys.end; ++y) {
        const std::span <std::uint8_t> row = grid.row(y);
        for (int x = xs.first; x < xs.end; ++x) {
            detail::shade(row[static_cast <std::size_t>(x)], colour_at, x, y);
        }
    }
}

/// shade_pixels() over the whole of @p grid.
template <pixel_grid G, pixel_shader F>
void shade_pixels(const G& grid, F&& colour_at) {
    shade_pixels(grid, neutrino::rect{0, 0, grid.width(), grid.height()}, colour_at);
}

/// Blocks of @p block pixels from the top left of @p grid, each of the colour `colour_at`
/// gives for its top left pixel; the blocks at the right and bottom are cut by the edges.
/// @throws std::invalid_argument when a side of @p block is not above 0.
template <pixel_grid G, pixel_shader F>
void shade_blocks(const G& grid, neutrino::dim block, F&& colour_at) {
    if (block.width <= 0 || block.height <= 0) {
        throw std::invalid_argument("shade_blocks: a block side is not above 0");
    }
    for (int y0 = 0; y0 < grid.height(); y0 += block.height) {
        for (int x0 = 0; x0 < grid.width(); x0 += block.width) {
            std::uint8_t c = 0;
            if constexpr (std::same_as <std::invoke_result_t <F&, int, int>, std::uint8_t>) {
                c = colour_at(x0, y0);
            } else if (const std::optional <std::uint8_t> o = colour_at(x0, y0)) {
                c = *o;
            } else {
                continue;
            }
            const int x1 = euler::min(x0 + block.width, grid.width());
            const int y1 = euler::min(y0 + block.height, grid.height());
            for (int y = y0; y < y1; ++y) {
                const std::span <std::uint8_t> row = grid.row(y);
                for (int x = x0; x < x1; ++x) {
                    row[static_cast <std::size_t>(x)] = c;
                }
            }
        }
    }
}

/// Rows @p first_row to @p end_row - 1 of @p grid, whole, each of the colour `colour_of_row(y)`.
template <pixel_grid G, typename F>
    requires std::same_as <std::invoke_result_t <F&, int>, std::uint8_t>
void fill_rows(const G& grid, int first_row, int end_row, F&& colour_of_row) {
    const clipped_run <int> ys = clip_run(first_row, end_row, grid.height());
    for (int y = ys.first; y < ys.end; ++y) {
        const std::uint8_t c = colour_of_row(y);
        for (std::uint8_t& pixel : grid.row(y)) {
            pixel = c;
        }
    }
}

/// Rows @p first_row to @p end_row - 1 of @p grid, whole, in @p colour.
template <pixel_grid G>
void fill_rows(const G& grid, int first_row, int end_row, std::uint8_t colour) {
    fill_rows(grid, first_row, end_row, [colour](int) { return colour; });
}

/// Column @p x of @p grid from row @p first_row to @p end_row - 1, in @p colour; rows off the grid
/// are left out, and so is a column off it.
template <pixel_grid G>
void fill_column(const G& grid, int x, int first_row, int end_row, std::uint8_t colour) {
    if (x < 0 || x >= grid.width()) {
        return;
    }
    const clipped_run <int> ys = clip_run(first_row, end_row, grid.height());
    for (int y = ys.first; y < ys.end; ++y) {
        grid.row(y)[static_cast <std::size_t>(x)] = colour;
    }
}

/// The rows of @p from, an effect's own picture as wide as @p grid packed row after row, copied
/// onto the grid from its row @p first_row on, as many as fit in both, as copy_rows() copies
/// between packed pictures.
/// @throws std::invalid_argument for a @p first_row above the first.
template <pixel_grid G>
void copy_rows(const G& grid, std::span <const std::uint8_t> from, int first_row = 0) {
    if (first_row < 0) {
        throw std::invalid_argument("copy_rows: a row above the first");
    }
    const auto width = static_cast <std::size_t>(grid.width());
    const std::size_t rows_from = width == 0 ? 0 : from.size() / width;
    const std::size_t rows_to = static_cast <std::size_t>(grid.height());
    const auto first = static_cast <std::size_t>(first_row);
    const std::size_t rows = first >= rows_to ? 0 : euler::min(rows_from, rows_to - first);
    for (std::size_t y = 0; y < rows; ++y) {
        const std::span <const std::uint8_t> source = from.subspan(y * width, width);
        const std::span <std::uint8_t> row = grid.row(first_row + static_cast <int>(y));
        for (std::size_t x = 0; x < width; ++x) {
            row[x] = source[x];
        }
    }
}

/// Each pixel of @p grid through @p table, row by row, as remap_indices() remaps a packed
/// picture.
template <pixel_grid G>
void remap_indices(const G& grid, const index_table& table) noexcept {
    for (int y = 0; y < grid.height(); ++y) {
        remap_indices(grid.row(y), table);
    }
}

/// Pixel @p at of @p grid in @p colour, when it lies on the grid.
/// @return whether it did.
template <pixel_grid G>
bool plot_dot(const G& grid, neutrino::point at, std::uint8_t colour) noexcept {
    if (at.x < 0 || at.y < 0 || at.x >= grid.width() || at.y >= grid.height()) {
        return false;
    }
    grid.row(at.y)[static_cast <std::size_t>(at.x)] = colour;
    return true;
}

/// The pixels of Bresenham's line from @p from to @p to on @p grid, both ends included, each
/// becoming `write(pixel)`; pixels off the grid are left out.
template <pixel_grid G, typename W>
    requires std::same_as <std::invoke_result_t <W&, std::uint8_t>, std::uint8_t>
void for_each_line_pixel(const G& grid, neutrino::point from, neutrino::point to, W&& write) {
    for (const auto p : bresenham_line_pixels(from, to)) {
        if (p.x() >= 0 && p.x() < grid.width() && p.y() >= 0 && p.y() < grid.height()) {
            std::uint8_t& pixel = grid.row(p.y())[static_cast <std::size_t>(p.x())];
            pixel = write(pixel);
        }
    }
}

/// The entry at (@p x, @p y) of @p picture, packed row after row, @p size.width entries a row:
/// a coordinate beyond an edge reads the entry on the edge.
[[nodiscard]] inline std::uint8_t sample_clamped(std::span <const std::uint8_t> picture, neutrino::dim size, int x,
                                                 int y) noexcept {
    const int column = euler::clamp(x, 0, size.width - 1);
    const int row = euler::clamp(y, 0, size.height - 1);
    return picture[static_cast <std::size_t>(row) * static_cast <std::size_t>(size.width)
                   + static_cast <std::size_t>(column)];
}

/// @p pixel with @p amount added, kept within 0 to 255.
[[nodiscard]] constexpr std::uint8_t saturating_add(std::uint8_t pixel, int amount) noexcept {
    return static_cast <std::uint8_t>(euler::clamp(static_cast <int>(pixel) + amount, 0, 255));
}

namespace detail {
    /// @p a / @p b rounded down, for @p b above 0.
    [[nodiscard]] constexpr int floor_div(int a, int b) noexcept {
        const int q = a / b;
        return (a % b != 0 && a < 0) ? q - 1 : q;
    }
}

/// Whether (@p x, @p y) lies in an odd cell of a checkerboard of @p cell_width by
/// @p cell_height cells, the cell at 0, 0 even; the cells go on to the left and above 0.
/// @throws std::invalid_argument when a side of a cell is not above 0.
[[nodiscard]] constexpr bool checker(int x, int y, int cell_width, int cell_height) {
    if (cell_width <= 0 || cell_height <= 0) {
        throw std::invalid_argument("checker: a side of a cell is not above 0");
    }
    return ((detail::floor_div(x, cell_width) + detail::floor_div(y, cell_height)) & 1) != 0;
}

/// checker() of square cells.
[[nodiscard]] constexpr bool checker(int x, int y, int cell = 1) {
    return checker(x, y, cell, cell);
}

// Not for floats, which would be cut toward 0: a board on a plane is checker(u, v) of unit cells,
// which rounds down.
template <std::floating_point T>
bool checker(T u, T v, int cell) = delete;
template <std::floating_point T>
bool checker(T u, T v, int cell_width, int cell_height) = delete;

/// checker() of unit cells on a plane: the cell of (@p u, @p v) is their whole parts, rounded
/// down.
[[nodiscard]] inline bool checker(float u, float v) noexcept {
    return ((static_cast <long long>(euler::floor(u)) + static_cast <long long>(euler::floor(v))) & 1) != 0;
}

/// A small shape to stamp round a point: @p width by @p height weights, row after row, a
/// weight of 0 outside the shape; the weight at @p anchor lands on the point.
struct footprint {
    int width = 0;
    int height = 0;
    neutrino::point anchor{};
    std::span <const std::uint8_t> weights;
};

/// @p shape stamped on @p grid with its anchor at @p at: each pixel under a weight above 0
/// becomes `write(pixel, weight)`; pixels off the grid are left out.
/// @throws std::invalid_argument when @p shape's weights are not width by height; nothing is
///         written then.
template <pixel_grid G, typename W>
    requires std::same_as <std::invoke_result_t <W&, std::uint8_t, std::uint8_t>, std::uint8_t>
void stamp(const G& grid, neutrino::point at, const footprint& shape, W&& write) {
    if (shape.width < 0 || shape.height < 0
        || shape.weights.size() != static_cast <std::size_t>(shape.width) * static_cast <std::size_t>(shape.height)) {
        throw std::invalid_argument("stamp: the weights are not the footprint's width by height");
    }
    const int left = at.x - shape.anchor.x;
    const int top = at.y - shape.anchor.y;
    const clipped_run <int> xs = clip_run(left, left + shape.width, grid.width());
    const clipped_run <int> ys = clip_run(top, top + shape.height, grid.height());
    for (int y = ys.first; y < ys.end; ++y) {
        const std::span <std::uint8_t> row = grid.row(y);
        const std::size_t first_weight = static_cast <std::size_t>(y - top) * static_cast <std::size_t>(shape.width);
        const std::span <const std::uint8_t> weights = shape.weights.subspan(first_weight);
        for (int x = xs.first; x < xs.end; ++x) {
            const std::uint8_t weight = weights[static_cast <std::size_t>(x - left)];
            if (weight != 0) {
                std::uint8_t& pixel = row[static_cast <std::size_t>(x)];
                pixel = write(pixel, weight);
            }
        }
    }
}

/// @p mask stamped on @p grid with its top left at @p at, each of its set pixels a @p scale by
/// @p scale block in `colour_of_row(mask_row)`, so a text's rows can shade; pixels off the grid
/// are left out. A mask from neutrino::text_mask() stamps a line of text.
/// @throws std::invalid_argument when @p scale is not above 0; nothing is written then.
template <pixel_grid G, typename F>
    requires std::same_as <std::invoke_result_t <F&, int>, std::uint8_t>
void stamp_mask(const G& grid, neutrino::point at, const neutrino::bitmask& mask, F&& colour_of_row, int scale = 1) {
    if (scale <= 0) {
        throw std::invalid_argument("stamp_mask: the scale is not above 0");
    }
    for (int my = 0; my < mask.height(); ++my) {
        const std::uint8_t colour = colour_of_row(my);
        for (int mx = 0; mx < mask.width(); ++mx) {
            if (!mask.get(mx, my)) {
                continue;
            }
            for (int by = 0; by < scale; ++by) {
                const int y = at.y + my * scale + by;
                if (y < 0 || y >= grid.height()) {
                    continue;
                }
                const std::span <std::uint8_t> row = grid.row(y);
                for (int bx = 0; bx < scale; ++bx) {
                    const int x = at.x + mx * scale + bx;
                    if (x >= 0 && x < grid.width()) {
                        row[static_cast <std::size_t>(x)] = colour;
                    }
                }
            }
        }
    }
}

/// @p mask stamped on @p grid in the one @p colour (stamp_mask() above).
/// @throws std::invalid_argument when @p scale is not above 0; nothing is written then.
template <pixel_grid G>
void stamp_mask(const G& grid, neutrino::point at, const neutrino::bitmask& mask, std::uint8_t colour, int scale = 1) {
    stamp_mask(grid, at, mask, [colour](int) { return colour; }, scale);
}

/**
 * @brief The rows of the triangle @p a, @p b, @p c, as the canvas's fill_polygon fills it:
 *        `span(y, x_begin, x_end)` for each row from the top, x_end left out.
 *
 * The corners are positions, pixel (x, y)'s centre at (x + 0.5, y + 0.5). A pixel is inside
 * when its centre is, or lies on a left or top edge, so triangles that share an edge share no
 * pixel. Only the spans inside @p clip are given, and none that is empty; a triangle with a
 * corner that is not a finite number gives none.
 */
template <typename F>
    requires std::invocable <F&, int, int, int>
void for_each_triangle_span(neutrino::render_pos a, neutrino::render_pos b, neutrino::render_pos c,
                            const neutrino::rect& clip, F&& span) {
    for (const neutrino::render_pos& p : {a, b, c}) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) {
            return;
        }
    }
    if (a.y > b.y) { std::swap(a, b); }
    if (a.y > c.y) { std::swap(a, c); }
    if (b.y > c.y) { std::swap(b, c); }

    // The x at row centre @p yc of the edge from p to q, which spans it.
    const auto cross = [](neutrino::render_pos p, neutrino::render_pos q, double yc) {
        const auto px = static_cast <double>(p.x);
        const auto py = static_cast <double>(p.y);
        return px + (yc - py) * (static_cast <double>(q.x) - px) / (static_cast <double>(q.y) - py);
    };
    const double top = euler::max(euler::ceil(static_cast <double>(a.y) - 0.5), static_cast <double>(clip.y));
    const double bottom = euler::min(euler::ceil(static_cast <double>(c.y) - 0.5),
                                     static_cast <double>(clip.y + clip.h));
    if (!(top < bottom)) {
        return;
    }
    const auto left_edge = static_cast <double>(clip.x);
    const auto right_edge = static_cast <double>(clip.x + clip.w);
    for (auto y = static_cast <int>(top); static_cast <double>(y) < bottom; ++y) {
        const double yc = static_cast <double>(y) + 0.5;
        const double x_long = cross(a, c, yc);
        const double x_short = yc < static_cast <double>(b.y) ? cross(a, b, yc) : cross(b, c, yc);
        const double x_left = euler::min(x_long, x_short);
        const double x_right = euler::max(x_long, x_short);
        const double x_begin = euler::max(euler::ceil(x_left - 0.5), left_edge);
        const double x_end = euler::min(euler::ceil(x_right - 0.5), right_edge);
        if (x_begin < x_end) {
            span(y, static_cast <int>(x_begin), static_cast <int>(x_end));
        }
    }
}

/// A value that varies evenly across a triangle, such as a texture coordinate, from its values
/// at the corners: at(x, y) reads it anywhere on the plane. A triangle of no area has its value
/// at @p a everywhere.
class triangle_plane {
public:
    triangle_plane(neutrino::render_pos a, neutrino::render_pos b, neutrino::render_pos c, float at_a, float at_b,
                   float at_c) noexcept
        : m_origin(a), m_value(at_a) {
        const float bx = b.x - a.x;
        const float by = b.y - a.y;
        const float cx = c.x - a.x;
        const float cy = c.y - a.y;
        const float area = bx * cy - cx * by;
        if (area != 0.0f) {
            m_dx = ((at_b - at_a) * cy - (at_c - at_a) * by) / area;
            m_dy = ((at_c - at_a) * bx - (at_b - at_a) * cx) / area;
        }
    }

    [[nodiscard]] float at(float x, float y) const noexcept {
        return m_value + m_dx * (x - m_origin.x) + m_dy * (y - m_origin.y);
    }

private:
    neutrino::render_pos m_origin;
    float m_value;
    float m_dx = 0.0f;
    float m_dy = 0.0f;
};

} // namespace demoscene
