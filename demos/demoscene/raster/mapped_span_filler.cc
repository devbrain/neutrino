#include "mapped_span_filler.hh"
#include "../runtime/turbo_pascal_real.hh"
#include "../runtime/x86_conversion.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace demoscene {

namespace {

constexpr std::size_t page_bytes = 64000;
constexpr std::size_t map_bytes = 65536;
constexpr int screen_columns = 320;
constexpr int last_row = 199;
constexpr int last_column = 319;
constexpr std::uint16_t texture_end = 32767;
constexpr int texels = 10;                  // a texel's values, 0 to 9
constexpr int environment_values = 128;     // the environment's, 0 to 127
constexpr std::size_t shade_row = 256;

[[nodiscard]] constexpr std::uint16_t word_sum(std::uint16_t a, std::uint16_t b) noexcept {
    return static_cast <std::uint16_t>(a + b);
}

[[nodiscard]] constexpr std::int16_t signed_word(int v) noexcept {
    return static_cast <std::int16_t>(static_cast <std::uint16_t>(v));
}

/// cwd, then idiv: @p a − @p b in 16 bits over @p count, rounded toward 0.
/// @throws std::domain_error where IDIV traps: a count of 0, or −32768 over −1.
[[nodiscard]] std::uint16_t word_step(std::uint16_t a, std::uint16_t b, std::int16_t count) {
    const std::int16_t difference = signed_word(a - b);
    if (count == 0 || (count == -1 && difference == std::numeric_limits <std::int16_t>::min())) {
        throw std::domain_error("mapped_span_filler: a division the 386 traps on");
    }
    return static_cast <std::uint16_t>(difference / count);
}

/// What an edge or a span steps along: its depth, the texture's place and the environment's.
struct walk {
    std::uint16_t depth = 0;
    std::uint16_t texture_x = 0;
    std::uint16_t texture_y = 0;
    std::uint16_t environment_x = 0;
    std::uint16_t environment_y = 0;

    void step(const walk& by) noexcept {
        depth = word_sum(depth, by.depth);
        texture_x = word_sum(texture_x, by.texture_x);
        texture_y = word_sum(texture_y, by.texture_y);
        environment_x = word_sum(environment_x, by.environment_x);
        environment_y = word_sum(environment_y, by.environment_y);
    }
};

/// The steps from @p from to @p to over @p count.
[[nodiscard]] walk steps(const walk& from, const walk& to, std::int16_t count) {
    return {word_step(to.depth, from.depth, count), word_step(to.texture_x, from.texture_x, count),
            word_step(to.texture_y, from.texture_y, count), word_step(to.environment_x, from.environment_x, count),
            word_step(to.environment_y, from.environment_y, count)};
}

} // namespace

void mapped_span_filler::begin_face() noexcept {
    for (row& r : m_rows) {
        r.start = last_column;
        r.end = 0;
    }
    m_min_y = last_row;
    m_max_y = 0;
}

void mapped_span_filler::edge(const fixed_point_corner& from, const fixed_point_corner& to, int number, int corners) {
    // the texture's corners at the edge's ends
    std::uint16_t from_x = 0;
    std::uint16_t from_y = 0;
    std::uint16_t to_x = 0;
    std::uint16_t to_y = 0;
    switch (number) {
        case 1:
            from_y = texture_end;
            to_x = texture_end;
            to_y = texture_end;
            break;
        case 2:
            from_x = texture_end;
            from_y = texture_end;
            to_x = texture_end;
            break;
        case 3:
            from_x = texture_end;
            to_y = corners == 3 ? texture_end : 0;
            break;
        case 4:
            to_y = texture_end;
            break;
        default:
            return;
    }
    m_min_y = std::min(m_min_y, from.y);
    m_max_y = std::max(m_max_y, from.y);
    const walk a{static_cast <std::uint16_t>(from.z), from_x, from_y, from.environment_x, from.environment_y};
    const walk b{static_cast <std::uint16_t>(to.z), to_x, to_y, to.environment_x, to.environment_y};
    // walked from its top end; one walked up the corners sets either end of its rows' spans
    const bool upward = from.y > to.y;
    const fixed_point_corner& top = upward ? to : from;
    const fixed_point_corner& bottom = upward ? from : to;
    if (bottom.y < 0 || top.y > last_row) {
        return;
    }
    const std::int16_t count = signed_word(bottom.y - top.y + 1);
    const walk by = upward ? steps(b, a, count) : steps(a, b, count);
    const std::int32_t x_step = fixed_quotient(std::int64_t{signed_word(bottom.x - top.x)} * 65536,
                                               static_cast <std::uint16_t>(count));
    walk at = upward ? b : a;
    auto x = static_cast <std::int32_t>(static_cast <std::uint32_t>(static_cast <std::uint16_t>(top.x)) << 16);
    int y = top.y;
    for (; y < 0; ++y) {
        at.step(by);
        x = x86_sum(x, x_step);
    }
    const int last = std::min <int>(bottom.y, last_row);
    for (; y <= last; ++y) {
        row& r = m_rows[static_cast <std::size_t>(y)];
        const auto column = static_cast <std::int16_t>(x >> 16);
        if (r.start > column) {
            r.start = column;
            r.start_depth = at.depth;
            r.start_texture_x = at.texture_x;
            r.start_texture_y = at.texture_y;
            r.start_environment_x = at.environment_x;
            r.start_environment_y = at.environment_y;
        }
        if (upward && r.end < column) {
            r.end = column;
            r.end_depth = at.depth;
            r.end_texture_x = at.texture_x;
            r.end_texture_y = at.texture_y;
            r.end_environment_x = at.environment_x;
            r.end_environment_y = at.environment_y;
        }
        at.step(by);
        x = x86_sum(x, x_step);
    }
}

void mapped_span_filler::fill(std::span <std::uint8_t> page, std::span <std::int8_t> depth, const span_maps& maps,
                              std::uint8_t color_add, span_columns columns) const {
    if (page.size() < page_bytes || depth.size() < page_bytes || maps.environment.size() < map_bytes ||
        maps.texture.size() < map_bytes || maps.shades.size() < map_bytes) {
        throw std::invalid_argument("mapped_span_filler: a page or a map too small");
    }
    const int first = std::clamp <int>(m_min_y, 0, last_row);
    const int last = std::clamp <int>(m_max_y, 0, last_row);
    for (int y = first; y <= last; ++y) {
        const row& r = m_rows[static_cast <std::size_t>(y)];
        if (r.start >= last_column || r.end <= 0) {
            continue;
        }
        // the span's pixels from its start, stepped whether drawn or not; a clipped span's off the
        // screen are passed over, and it ends at the screen's right edge
        const bool every = columns == span_columns::every;
        const auto width = static_cast <std::uint16_t>(r.end - r.start);
        const auto pixels = static_cast <std::uint16_t>(every ? width + 1 : (width >> 1) + 1);
        const auto count = static_cast <std::int16_t>(pixels);
        const int stride = every ? 1 : 2;
        const int first_column = every                              ? r.start
                                 : columns == span_columns::even ? r.start & ~1
                                                                    : r.start | 1;
        const walk from{r.start_depth, r.start_texture_x, r.start_texture_y, r.start_environment_x,
                        r.start_environment_y};
        const walk to{r.end_depth, r.end_texture_x, r.end_texture_y, r.end_environment_x, r.end_environment_y};
        const walk by = steps(from, to, count);
        walk at = from;
        // a span's start is at most its end, as an edge setting its end sets its start as far;
        // its pixels are counted unsigned, as dec and jnz count them, and the clip goes by the
        // start, stride a pixel
        for (int k = 0; k < pixels && r.start + stride * k <= last_column; ++k) {
            if (r.start + stride * k >= 0) {
                const auto at_pixel = static_cast <std::size_t>(y * screen_columns + first_column + stride * k);
                const auto z = static_cast <std::int8_t>(at.depth >> 8);
                if (z < depth[at_pixel]) {
                    const std::uint8_t environment =
                        maps.environment[(at.environment_y & 0xFF00u) | (at.environment_x >> 8)];
                    const std::uint8_t texel = maps.texture[(at.texture_y & 0xFF00u) | (at.texture_x >> 8)];
                    page[at_pixel] = static_cast <std::uint8_t>(maps.shades[(texel << 8) | environment] + color_add);
                    depth[at_pixel] = z;
                }
            }
            at.step(by);
        }
    }
}

void mapped_span_filler::draw(const fixed_point_object& object, std::span <std::uint8_t> page,
                              std::span <std::int8_t> depth,
                              const span_maps& maps, const span_fill_params& params) {
    for (std::size_t n = 0; n < object.faces.size(); ++n) {
        const fixed_point_face& f = object.faces[n];
        if (f.turned_normal.z >= 13107) {
            continue;
        }
        begin_face();
        const auto corner = [&](int k) -> const fixed_point_corner& {
            return object.points[f.corner[static_cast <std::size_t>(k)]];
        };
        for (int k = 1; k < f.corners; ++k) {
            edge(corner(k - 1), corner(k), k, f.corners);
        }
        edge(corner(f.corners - 1), corner(0), f.corners, f.corners);
        // Two Colours: 128 on the faces counted from 1 that are odd, so the even ones counted from
        // 0, and 0 on the others
        const std::uint8_t add = !params.two_colors ? params.color_add
                                 : n % 2 == 0       ? std::uint8_t{128}
                                                    : std::uint8_t{0};
        fill(page, depth, maps, add, params.columns);
    }
}

std::vector <std::uint8_t> span_shade_table() {
    namespace tp = turbo_pascal;
    const double point_26 = tp::software_real(0.26);
    std::vector <std::uint8_t> table(map_bytes);
    for (int t = 0; t < texels; ++t) {
        for (int v = 0; v < environment_values; ++v) {
            std::uint8_t shade = 0;
            if (v <= 100) {
                const long r = std::lround(tp::software_product(t * 28, tp::software_ratio(v, 355)));
                shade = static_cast <std::uint8_t>(r > 0 ? r >> 1 : 0);
            } else {
                const double over = tp::software_sum(355, -tp::software_ratio(v - 101, point_26));
                const double first = tp::software_product(t * 28, tp::software_ratio(v, over));
                const double second = tp::software_ratio(v - 101, 1.6875);
                const double third =
                    tp::software_product(tp::software_product(tp::software_ratio(v - 101, 27), 9 - t), 4);
                const long r = std::lround(tp::software_sum(tp::software_sum(first, second), third));
                shade = static_cast <std::uint8_t>(r < 127 ? r >> 1 : 63);
            }
            table[static_cast <std::size_t>(t) * shade_row + static_cast <std::size_t>(v)] = shade;
        }
    }
    return table;
}

} // namespace demoscene
