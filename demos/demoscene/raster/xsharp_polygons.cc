#include "xsharp_polygons.hh"
#include "../geometry/fixed_math.hh"
#include "../runtime/x86_conversion.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

constexpr int width = xsharp_page.width;
constexpr int height = xsharp_page.height;

void check_page(std::span <const std::uint8_t> page) {
    if (page.size() < static_cast <std::size_t>(width * height)) {
        throw std::invalid_argument("xsharp: a page of " + std::to_string(page.size()) + " pixels, under 320x240");
    }
}

// A 16-bit int in 16.16, as INT_TO_FIXED makes it
[[nodiscard]] std::int32_t to_fixed(int v) noexcept {
    return static_cast <std::int32_t>(static_cast <std::int16_t>(v)) * 65536;
}

void fill_row(std::span <std::uint8_t> page, int y, int left, int right, std::uint8_t color) {
    const auto row = page.subspan(static_cast <std::size_t>(y * width));
    std::fill(row.begin() + left, row.begin() + right + 1, color);
}

// HLine: a row's ends
struct row_ends {
    int start = 0;
    int end = 0;
};

// ScanEdge: the rows of a side from (x1, y1) down to before y2, their x into @p rows from @p at on,
// as starts or as ends; past the rows' end they are lost. The library keeps the error term in 16
// bits; a side scanned is at most 32768 rows, a taller polygon's row count being below 0 in 16
// bits, so the term's sums stay within them
void scan_edge(int x1, int y1, int x2, int y2, bool set_start, bool skip_first, std::vector <row_ends>& rows,
               std::size_t& at) {
    if (y2 <= y1) {
        return;
    }
    const auto store = [&](int x) {
        if (at < rows.size()) {
            (set_start ? rows[at].start : rows[at].end) = static_cast <std::int16_t>(x);
        }
        ++at;
    };
    const int rise = static_cast <std::uint16_t>(y2 - y1);
    const int delta = x86_difference16(x2, x1);
    int x = x1;
    if (delta == 0) {
        for (int k = skip_first ? 1 : 0; k < rise; ++k) {
            store(x);
        }
        return;
    }
    const int advance = delta < 0 ? -1 : 1;
    const int run = static_cast <std::uint16_t>(delta < 0 ? -delta : delta);
    int error = delta < 0 ? 1 - rise : 0;
    const int step = run > rise ? advance * (run / rise) : 0;      // X-major: whole pixels a row
    const int error_step = run > rise ? run % rise : run;
    for (int k = 0; k < rise; ++k) {
        if (k > 0 || !skip_first) {
            store(x);
        }
        if (run == rise) {
            x += advance;
            continue;
        }
        x += step;
        error += error_step;
        if (error > 0) {
            x += advance;
            error -= rise;
        }
    }
}

// The texture-mapped polygon's corners and texture, and the bottom corner its edges end at
struct textured_polygon {
    std::span <const neutrino::point> corners;
    std::span <const neutrino::point> texture_corners;
    xsharp_texture texture;
    int bottom = 0;
};

// EdgeScan: where a side of a texture-mapped polygon is, on the screen and in the texture
struct edge_scan {
    int direction = 0;              // through the corners: −1 for the left edge, 1 for the right
    int remaining = 0;              // rows left on this side, in 16 bits
    int end = 0;                    // the corner this side ends at
    std::int32_t source_x = 0;      // the texture's place, 16.16
    std::int32_t source_y = 0;
    std::int32_t step_x = 0;        // its step a row
    std::int32_t step_y = 0;
    int x = 0;                      // on the screen, stepped as Bresenham steps
    int x_step = 0;
    int x_direction = 0;
    int error = 0;
    int error_up = 0;
    int error_down = 0;
};

// SetUpEdge: the side from corner @p from on, the sides without rows passed over; false where it
// would start at the bottom corner
bool set_up_edge(edge_scan& edge, int from, const textured_polygon& polygon) {
    const auto n = static_cast <int>(polygon.corners.size());
    const auto at = [](std::span <const neutrino::point> points, int i) {
        return points[static_cast <std::size_t>(i)];
    };
    for (;;) {
        if (from == polygon.bottom) {
            return false;
        }
        int next = from + edge.direction;
        if (next >= n) {
            next = 0;
        } else if (next < 0) {
            next = n - 1;
        }
        edge.remaining = x86_difference16(at(polygon.corners, next).y, at(polygon.corners, from).y);
        if (edge.remaining != 0) {
            const std::int32_t rows = to_fixed(edge.remaining);
            edge.end = next;
            edge.source_x = to_fixed(at(polygon.texture_corners, from).x);
            edge.source_y = to_fixed(at(polygon.texture_corners, from).y);
            edge.step_x = fixed_divide(x86_difference(to_fixed(at(polygon.texture_corners, next).x), edge.source_x),
                                       rows);
            edge.step_y = fixed_divide(x86_difference(to_fixed(at(polygon.texture_corners, next).y), edge.source_y),
                                       rows);
            edge.x = at(polygon.corners, from).x;
            int run = x86_difference16(at(polygon.corners, next).x, at(polygon.corners, from).x);
            if (run < 0) {
                edge.x_direction = -1;
                run = static_cast <std::int16_t>(-run);
                edge.error = 1 - edge.remaining;
                edge.x_step = static_cast <std::int16_t>(-(run / edge.remaining));
            } else {
                edge.x_direction = 1;
                edge.error = 0;
                edge.x_step = static_cast <std::int16_t>(run / edge.remaining);
            }
            edge.error_up = static_cast <std::int16_t>(run % edge.remaining);
            edge.error_down = edge.remaining;
            return true;
        }
        from = next;
    }
}

// StepEdge: the side a row down, or the next side; false where there is none
bool step_edge(edge_scan& edge, const textured_polygon& polygon) {
    edge.remaining = static_cast <std::int16_t>(edge.remaining - 1);
    if (edge.remaining == 0) {
        return set_up_edge(edge, edge.end, polygon);
    }
    edge.source_x = x86_sum(edge.source_x, edge.step_x);
    edge.source_y = x86_sum(edge.source_y, edge.step_y);
    edge.x = static_cast <std::int16_t>(edge.x + edge.x_step);
    edge.error = static_cast <std::int16_t>(edge.error + edge.error_up);
    if (edge.error > 0) {
        edge.x = static_cast <std::int16_t>(edge.x + edge.x_direction);
        edge.error = static_cast <std::int16_t>(edge.error - edge.error_down);
    }
    return true;
}

// The texel a place in 16.16 rounds to, ⌊place + 1/2⌋, its whole part in 16 bits
[[nodiscard]] std::int64_t rounded_texel(std::int64_t place) noexcept {
    const std::int64_t half_up = place + 0x8000;
    return half_up >= 0 ? half_up / 65536 : -((-half_up + 65535) / 65536);
}

// ScanOutLine: row @p y from the left edge to before the right one
void scan_out_line(std::span <std::uint8_t> page, int y, const edge_scan& left, const edge_scan& right,
                   const xsharp_texture& texture) {
    int x = left.x;
    int end = right.x;
    if (end <= 0 || x >= width || end <= x) {
        return;
    }
    const std::int32_t across = to_fixed(end - x);
    std::int32_t source_x = left.source_x;
    std::int32_t source_y = left.source_y;
    const std::int32_t step_x = fixed_divide(x86_difference(right.source_x, source_x), across);
    const std::int32_t step_y = fixed_divide(x86_difference(right.source_y, source_y), across);
    source_x = x86_sum(source_x, step_x >> 1);
    source_y = x86_sum(source_y, step_y >> 1);
    end = std::min(end, width);
    if (x < 0) {
        const std::int32_t clipped = to_fixed(-x);
        source_x = x86_sum(source_x, fixed_multiply_rounded(step_x, clipped));
        source_y = x86_sum(source_y, fixed_multiply_rounded(step_y, clipped));
        x = 0;
    }
    const auto row = page.subspan(static_cast <std::size_t>(y * width));
    for (int k = 0; x + k < end; ++k) {
        // the library steps a 16-bit pointer into the texture by the places' whole parts
        const std::int64_t column = rounded_texel(source_x + static_cast <std::int64_t>(k) * step_x);
        const std::int64_t line = rounded_texel(source_y + static_cast <std::int64_t>(k) * step_y);
        const auto texel = static_cast <std::uint16_t>(column + texture.width * line);
        if (texel < texture.pixels.size()) {
            row[static_cast <std::size_t>(x + k)] = texture.pixels[texel];
        }
    }
}

// The light a lit face takes: the ambient light, if it takes it and it is on, and the spotlights
// on that fall on its front, if it takes them
[[nodiscard]] xsharp_intensity face_light(const xsharp_object& object, const xsharp_face& face,
                                          const xsharp_face_paint& paint, const xsharp_lights& lights) {
    xsharp_intensity light = paint.ambient && lights.ambient_on ? lights.ambient : xsharp_intensity{};
    if (!paint.diffuse) {
        return light;
    }
    const fixed_vector& end = object.in_view.at(static_cast <std::size_t>(face.normal_end));
    const fixed_vector& start = object.in_view.at(static_cast <std::size_t>(face.corner[0]));
    const fixed_vector normal{x86_difference(end.x, start.x), x86_difference(end.y, start.y),
                              x86_difference(end.z, start.z)};
    for (const xsharp_spotlight& spot : lights.spots) {
        if (!spot.on) {
            continue;
        }
        const std::int32_t diffusion = x86_sum(x86_sum(fixed_multiply_rounded(spot.towards.x, normal.x),
                                                       fixed_multiply_rounded(spot.towards.y, normal.y)),
                                               fixed_multiply_rounded(spot.towards.z, normal.z));
        if (diffusion > 0) {
            light.red = x86_sum(light.red, fixed_multiply_rounded(spot.strength.red, diffusion));
            light.green = x86_sum(light.green, fixed_multiply_rounded(spot.strength.green, diffusion));
            light.blue = x86_sum(light.blue, fixed_multiply_rounded(spot.strength.blue, diffusion));
        }
    }
    return light;
}

} // namespace

void fill_xsharp_rectangle(std::span <std::uint8_t> page, const xsharp_rect& r, std::uint8_t color) {
    check_page(page);
    const int left = std::max(r.left, 0);
    const int top = std::max(r.top, 0);
    const int right = std::min(r.right, width);
    const int bottom = std::min(r.bottom, height);
    if (right <= left || bottom <= top) {
        return;
    }
    for (int y = top; y < bottom; ++y) {
        fill_row(page, y, left, right - 1, color);
    }
}

void fill_xsharp_polygon(std::span <std::uint8_t> page, std::span <const neutrino::point> corners,
                         std::uint8_t color) {
    check_page(page);
    const auto n = static_cast <int>(corners.size());
    if (n == 0) {
        return;
    }
    const auto at = [corners](int i) { return corners[static_cast <std::size_t>(i)]; };
    const auto forward = [n](int i) { return (i + 1) % n; };
    const auto backward = [n](int i) { return (i - 1 + n) % n; };
    int top_left = 0;
    int bottom = 0;
    int top_y = at(0).y;
    int bottom_y = top_y;
    for (int i = 1; i < n; ++i) {
        if (at(i).y < top_y) {
            top_left = i;
            top_y = at(i).y;
        } else if (at(i).y > bottom_y) {
            bottom = i;
            bottom_y = at(i).y;
        }
    }
    if (top_y == bottom_y) {
        return;
    }
    int top_right = top_left;
    while (at(top_right).y == top_y) {
        top_right = forward(top_right);
    }
    top_right = backward(top_right);
    while (at(top_left).y == top_y) {
        top_left = backward(top_left);
    }
    top_left = forward(top_left);
    int left_direction = -1;
    const bool flat_top = at(top_left).x != at(top_right).x;
    bool swap = false;
    if (flat_top) {
        swap = at(top_left).x > at(top_right).x;
    } else {
        const neutrino::point next = at(forward(top_right));
        const neutrino::point previous = at(backward(top_left));
        const long dxn = x86_difference16(next.x, at(top_left).x);
        const long dyn = x86_difference16(next.y, at(top_left).y);
        const long dxp = x86_difference16(previous.x, at(top_left).x);
        const long dyp = x86_difference16(previous.y, at(top_left).y);
        swap = x86_difference(static_cast <std::int32_t>(dxn * dyp), static_cast <std::int32_t>(dyn * dxp)) < 0;
    }
    if (swap) {
        left_direction = 1;
        std::swap(top_left, top_right);
    }
    const int length = static_cast <std::int16_t>(bottom_y - top_y - 1 + (flat_top ? 1 : 0));
    if (length <= 0) {
        return;
    }
    const int first_row = static_cast <std::int16_t>(top_y + 1 - (flat_top ? 1 : 0));
    std::vector <row_ends> rows(static_cast <std::size_t>(length));
    const auto scan_side = [&](int from, int direction, int x_offset, bool set_start) {
        std::size_t stored = 0;
        bool skip_first = !flat_top;
        int previous = from;
        int current = from;
        do {
            current = direction > 0 ? forward(current) : backward(current);
            scan_edge(at(previous).x + x_offset, at(previous).y, at(current).x + x_offset, at(current).y, set_start,
                      skip_first, rows, stored);
            previous = current;
            skip_first = false;
        } while (current != bottom);
    };
    scan_side(top_left, left_direction, 0, true);
    scan_side(top_right, -left_direction, -1, false);
    // DrawHorizontalLineList: the rows held to the page
    int count = length;
    int y = first_row;
    std::size_t first = 0;
    if (y < 0) {
        count -= -y;
        if (count <= 0) {
            return;
        }
        first = static_cast <std::size_t>(-y);
        y = 0;
    }
    if (y + count > height) {
        count -= y + count - height;
        if (count <= 0) {
            return;
        }
    }
    for (int k = 0; k < count; ++k) {
        const row_ends& ends = rows[first + static_cast <std::size_t>(k)];
        const int left = std::max(ends.start, 0);
        const int right = ends.end >= width ? width - 1 : ends.end;
        if (right >= left) {
            fill_row(page, y + k, left, right, color);
        }
    }
}

void draw_xsharp_textured_polygon(std::span <std::uint8_t> page, std::span <const neutrino::point> corners,
                                  std::span <const neutrino::point> texture_corners, const xsharp_texture& texture) {
    check_page(page);
    if (texture_corners.size() < corners.size()) {
        throw std::invalid_argument("draw_xsharp_textured_polygon: fewer texture corners than corners");
    }
    if (corners.size() < 3) {
        return;
    }
    textured_polygon polygon{corners, texture_corners, texture, 0};
    int top = 0;
    int top_y = 32767;
    int bottom_y = -32768;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        if (corners[i].y < top_y) {
            top_y = corners[i].y;
            top = static_cast <int>(i);
        }
        if (corners[i].y > bottom_y) {
            bottom_y = corners[i].y;
            polygon.bottom = static_cast <int>(i);
        }
    }
    if (top_y >= bottom_y) {
        return;
    }
    edge_scan left;
    left.direction = -1;
    (void) set_up_edge(left, top, polygon);
    edge_scan right;
    right.direction = 1;
    (void) set_up_edge(right, top, polygon);
    for (int y = top_y;; y = static_cast <std::int16_t>(y + 1)) {
        if (y >= height) {
            return;
        }
        if (y >= 0) {
            scan_out_line(page, y, left, right, texture);
        }
        if (!step_edge(left, polygon) || !step_edge(right, polygon)) {
            return;
        }
    }
}

void draw_xsharp_object(std::span <std::uint8_t> page, const xsharp_object& object,
                        std::span <const xsharp_face_paint> paints, const xsharp_lights& lights, xsharp_rect& erase) {
    check_page(page);
    const std::vector <xsharp_face>& faces = object.mesh.faces;
    if (paints.size() < faces.size()) {
        throw std::invalid_argument("draw_xsharp_object: " + std::to_string(paints.size()) + " paints for " +
                                    std::to_string(faces.size()) + " faces");
    }
    for (std::size_t i = 0; i < faces.size(); ++i) {
        const xsharp_face& face = faces[i];
        std::array <neutrino::point, 4> corners{};
        const auto n = static_cast <std::size_t>(face.corners);
        if (n < 3 || n > corners.size()) {
            throw std::invalid_argument("draw_xsharp_object: a face of " + std::to_string(face.corners) + " corners");
        }
        for (std::size_t j = 0; j < n; ++j) {
            corners[j] = object.on_screen.at(static_cast <std::size_t>(face.corner[j]));
        }
        const std::int32_t v1 = x86_difference16(corners[1].x, corners[0].x);
        const std::int32_t w1 = x86_difference16(corners[n - 1].x, corners[0].x);
        const std::int32_t v2 = x86_difference16(corners[1].y, corners[0].y);
        const std::int32_t w2 = x86_difference16(corners[n - 1].y, corners[0].y);
        if (x86_difference(v1 * w2, v2 * w1) <= 0) {
            continue;
        }
        for (std::size_t j = 0; j < n; ++j) {
            const neutrino::point& p = corners[j];
            if (p.x > erase.right) {
                erase.right = std::min(p.x, width);
            }
            if (p.y > erase.bottom) {
                erase.bottom = std::min(p.y, height);
            }
            if (p.x < erase.left) {
                erase.left = std::max(p.x, 0);
            }
            if (p.y < erase.top) {
                erase.top = std::max(p.y, 0);
            }
        }
        const std::span <const neutrino::point> polygon{corners.data(), n};
        const xsharp_face_paint& paint = paints[i];
        if (!paint.ambient && !paint.diffuse && !paint.textured) {
            fill_xsharp_polygon(page, polygon, paint.color_index);
        } else if (paint.textured) {
            draw_xsharp_textured_polygon(page, polygon, paint.texture_corners, paint.texture);
        } else {
            fill_xsharp_polygon(page, polygon, xsharp_color_index(xsharp_lit(paint.color,
                                                                             face_light(object, face, paint, lights))));
        }
    }
}

} // namespace demoscene
