#include "glass.hh"
#include "../../raster/lines.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <euler/vector/vector.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/// A facet of the program's polygon: its colour, a single bit, and its four corners.
struct facet {
    std::uint8_t color;
    std::array <euler::vec3i, 4> corners;
};

// The program's polygon: three facets at the sides of a box, in the order it draws them.
constexpr std::array <facet, 3> facets{{
    {32, {{{-40, -40, 50}, {40, -40, 50}, {40, 40, 50}, {-40, 40, 50}}}},
    {64, {{{-50, -40, -40}, {-50, -40, 40}, {-50, 40, 40}, {-50, 40, -40}}}},
    {128, {{{40, -50, -40}, {40, -50, 40}, {-40, -50, 40}, {-40, -50, -40}}}},
}};

constexpr euler::vec3i polygon_position{0, 0, 60};
constexpr int viewer_distance = 200;

/// The background's colours: entries 1 to 25, a 5 by 5 cell's.
constexpr int background_first = 1;
constexpr int ring_size = 25;
constexpr int ring_step = 5;

/// A row of a facet: the columns its edges reach on it, @c no_row_ends before they reach it.
struct row_ends {
    std::uint16_t x1;
    std::uint16_t x2;
};

constexpr std::uint16_t no_row_ends = 0xffff;

/// The palette the program builds: in the background's entries a cell of greys, black at its
/// corners and brightest along its middle row and column, so that it tiles into a grid; and six
/// mixes of the three tints laid over entries 0 to 24, all three's left black.
std::array <dac_color, 256> build_palette() {
    constexpr int base = 16;                // the greys are 5 and 10 above it
    std::array <dac_color, 256> pal{};
    const auto grey = [&pal](int index, int level) {
        pal[static_cast <std::size_t>(index)] = dac_color(level, level, level);
    };
    for (int row = 0; row < 5; ++row) {
        for (int shade = 1; shade <= 2; ++shade) {
            grey(1 + row * 5 + shade, base + shade * 5);
            grey(1 + row * 5 + 4 - shade, base + shade * 5);
        }
    }
    for (int column = 0; column < 5; ++column) {
        if (pal[static_cast <std::size_t>(1 + 5 + column)].r < base + 5) {
            grey(1 + 5 + column, base + 5);
            grey(1 + 15 + column, base + 5);
        }
        grey(1 + 10 + column, base + 10);
    }
    // A tint's entry: the grey weighted by a and the tint's level by b, over 32
    const auto mix = [](int shade, int a, int level, int b) { return (shade * a + level * b) / 32; };
    for (std::size_t i = 0; i < 25; ++i) {
        const dac_color c = pal[i];
        pal[32 + i] = dac_color(mix(c.r, 8, 26, 24), mix(c.g, 8, 0, 24), mix(c.b, 8, 0, 24));
        pal[64 + i] = dac_color(mix(c.r, 8, 0, 24), mix(c.g, 8, 26, 24), mix(c.b, 8, 0, 24));
        pal[128 + i] = dac_color(mix(c.r, 8, 0, 24), mix(c.g, 8, 0, 24), mix(c.b, 8, 26, 24));
        pal[96 + i] = dac_color(mix(c.r, 6, 23, 26), mix(c.g, 6, 23, 26), mix(c.b, 6, 0, 26));
        pal[160 + i] = dac_color(mix(c.r, 6, 23, 26), mix(c.g, 6, 0, 26), mix(c.b, 6, 23, 26));
        pal[192 + i] = dac_color(mix(c.r, 6, 0, 26), mix(c.g, 6, 23, 26), mix(c.b, 6, 23, 26));
    }
    return pal;
}

/**
 * @brief See-through facets: each facet is a bit of the palette index, ORed over what is under
 *        it, so each overlap picks its own colours.
 *
 * The background is a 5 by 5 cell of colours 1 to 25 repeated over the screen, greys that tile
 * into a grid. The three facets of a box are colours 32, 64 and 128, so a pixel under a facet
 * keeps the grey's place in the cell and gains the facet's bit: the palette holds the greys
 * tinted red, green and blue from 32, 64 and 128, yellow, magenta and cyan where two cross, and
 * black where all three cross. Each frame the background is copied to a work page; each facet's
 * corners are turned about x, then y, then z by the angles in degrees, each step rounded, moved
 * 60 away and projected, x' = 160 + 200·x / (z + 200); its edges are traced into a table of each
 * row's leftmost and rightmost column, and the facet's colour is ORed over each row's span. The
 * grid scrolls up without a pixel moving: the background's 25 entries slide by a row of the cell,
 * the first 5 moving to the end, and each mix's the same.
 *
 * Port notes: each mix's slide also copies its new first entry into the entry after its 25. The
 * polygon turns by 5, 10 and 1 degrees a frame, an angle past 360 wrapping by 360; Pascal's Reals
 * are doubles here. Enter starts the program again.
 */
class transparent_vectors final : public screen_effect {
public:
    transparent_vectors();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "I(x, y) = B(x, y) | 32·f1 | 64·f2 | 128·f3; x' = 160 + 200·x / (z + 200)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "TRNSVECT: three see-through facets ORed into the palette index over a scrolling grey grid.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // The program from its start: mode 13h set, the palette built and set, the angles 0, and the
    // loop's first work before its first retrace.
    void start();
    // The work page: the background, and the facets ORed over it.
    void draw_work_page();
    // Facet @p f turned by the angles, projected and ORed over the work page.
    void draw_facet(const facet& f);
    // MoveBackground: each ring of the palette slid by a row of the cell.
    void move_background();

    std::vector <std::uint8_t> m_background;
    std::vector <std::uint8_t> m_work;
    std::array <row_ends, screen_height> m_rows{};
    std::array <dac_color, 256> m_palette{};
    euler::vec3i m_angles{0, 0, 0};
};

transparent_vectors::transparent_vectors()
    : screen_effect(mode_13h),
      m_background(static_cast <std::size_t>(screen_width * screen_height)),
      m_work(m_background.size()) {
    for (int y = 0; y < screen_height; ++y) {
        for (int x = 0; x < screen_width; ++x) {
            m_background[static_cast <std::size_t>(y * screen_width + x)] =
                static_cast <std::uint8_t>(background_first + (y % 5) * 5 + x % 5);
        }
    }
    start();
}

void transparent_vectors::start() {
    m_palette = build_palette();
    m_angles = {0, 0, 0};
    new_screen().set_palette(0, std::span <const dac_color>(m_palette));
    draw_work_page();
    move_background();
}

void transparent_vectors::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void transparent_vectors::frame() {
    screen().set_palette(0, std::span <const dac_color>(m_palette));
    std::ranges::copy(m_work, screen().pixels().begin());
    m_angles += euler::vec3i{5, 10, 1};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        while (m_angles[axis] > 360) {
            m_angles[axis] -= 360;
        }
    }
    draw_work_page();
    move_background();
}

void transparent_vectors::draw_work_page() {
    m_work = m_background;
    for (const facet& f : facets) {
        draw_facet(f);
    }
}

void transparent_vectors::draw_facet(const facet& f) {
    std::ranges::fill(m_rows, row_ends{no_row_ends, no_row_ends});
    const auto radians = [](int degrees) { return degrees * std::numbers::pi / 180; };
    // Pascal's Round, halves away from 0
    const auto pascal_round = [](double v) { return static_cast <int>(std::lround(v)); };
    const double ctx = std::cos(radians(m_angles.x()));
    const double stx = std::sin(radians(m_angles.x()));
    const double cty = std::cos(radians(m_angles.y()));
    const double sty = std::sin(radians(m_angles.y()));
    const double ctz = std::cos(radians(m_angles.z()));
    const double stz = std::sin(radians(m_angles.z()));
    std::array <neutrino::point, 4> projected{};
    for (std::size_t n = 0; n < f.corners.size(); ++n) {
        int x = f.corners[n].x();
        int y = f.corners[n].y();
        int z = f.corners[n].z();
        int t = pascal_round(y * ctx - z * stx);
        z = pascal_round(y * stx + z * ctx);
        y = t;
        t = pascal_round(x * cty - z * sty);
        z = pascal_round(x * sty + z * cty);
        x = t;
        t = pascal_round(x * ctz - y * stz);
        y = pascal_round(x * stz + y * ctz);
        x = t;
        x += polygon_position.x();
        y += polygon_position.y();
        z += polygon_position.z();
        projected[n] = {screen_width / 2 + x * viewer_distance / (z + viewer_distance),
                        screen_height / 2 + y * viewer_distance / (z + viewer_distance)};
    }
    for (std::size_t n = 0; n < projected.size(); ++n) {
        for (const auto p : dahl_line_pixels(projected[n], projected[(n + 1) % projected.size()])) {
            // AddRasterToPoly: x kept to the screen, a row off it left out
            const auto x = static_cast <std::uint16_t>(std::clamp(p.x(), 0, screen_width - 1));
            if (p.y() < 0 || p.y() >= screen_height) {
                continue;
            }
            row_ends& row = m_rows[static_cast <std::size_t>(p.y())];
            if (row.x1 >= screen_width) {
                row = {x, x};
            } else if (x < row.x1) {
                row.x1 = x;
            } else if (x > row.x2) {
                row.x2 = x;
            }
        }
    }
    for (std::size_t y = 0; y < m_rows.size(); ++y) {
        const row_ends row = m_rows[y];
        if (row.x1 < screen_width && row.x2 < screen_width) {
            const auto first = m_work.begin() + static_cast <std::ptrdiff_t>(y * screen_width + row.x1);
            std::for_each(first, first + (row.x2 - row.x1 + 1), [&f](std::uint8_t& v) { v |= f.color; });
        }
    }
}

void transparent_vectors::move_background() {
    const auto ring = [this](int first) { return m_palette.begin() + first; };
    std::rotate(ring(background_first), ring(background_first + ring_step), ring(background_first + ring_size));
    for (const int mix : {32, 64, 128, 32 | 64, 32 | 128, 64 | 128}) {
        std::rotate(ring(mix), ring(mix + ring_step), ring(mix + ring_size));
        *ring(mix + ring_size) = *ring(mix);
    }
}

} // namespace

std::unique_ptr <effect_base> make_transparent_vectors() {
    return std::make_unique <transparent_vectors>();
}

} // namespace demoscene
