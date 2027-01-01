#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace demoscene {

namespace {

constexpr int band_first = 1;               // the band that turns: every entry but 0, the black
constexpr int band_last = 255;
constexpr int band_size = band_last - band_first + 1;
constexpr std::size_t grow_retraces = 105;  // a figure goes on over a second and a half
constexpr float slowest = 0.25f;            // the band's turn, entries a retrace
constexpr float fastest = 4.0f;
constexpr float speed_rate = 2.0f;          // the turn's change a second while + or - is held

constexpr float two_pi = euler::constants <float>::two_pi;
constexpr int right = screen_width - 1;
constexpr int bottom = screen_height - 1;
constexpr float half_width = 0.5f * static_cast <float>(right);
constexpr float half_height = 0.5f * static_cast <float>(bottom);

constexpr int fan_rays = 72;                // each hub's, 5° apart
constexpr float fan_apart = 2.5f;           // the pixels between neighbouring rays where they start

constexpr int ring_columns = 17;            // the ring's tiles round, 15 entries apart
constexpr int ring_rows = 5;                // and out
constexpr int ring_pieces = 15;             // each edge of the motif in pieces, an entry each
constexpr float ring_inner = 15.0f;         // the ring's inner radius
constexpr float ring_tile = two_pi / static_cast <float>(ring_columns);

/// A point of a ring tile: u round the ring and v out from its centre, 0 to 1 across the tile.
struct tile_point {
    float u;
    float v;
};

// The motif of a tile: its first edge out, its first edge round, a diamond inset in it and a
// smaller one inside, traced the other way round
constexpr tile_point ray[] = {{0.0f, 0.0f}, {0.0f, 1.0f}};
constexpr tile_point arc[] = {{0.0f, 0.0f}, {1.0f, 0.0f}};
constexpr tile_point outer_diamond[] = {
    {0.5f, 0.12f}, {0.88f, 0.5f}, {0.5f, 0.88f}, {0.12f, 0.5f}, {0.5f, 0.12f}};
constexpr tile_point inner_diamond[] = {
    {0.5f, 0.32f}, {0.32f, 0.5f}, {0.5f, 0.68f}, {0.68f, 0.5f}, {0.5f, 0.32f}};
constexpr std::array <std::span <const tile_point>, 4> motif{ray, arc, outer_diamond, inner_diamond};

// The themes: gradients over the band through four to six hues or black, the last stop the
// first's colour, so the band turns without a seam
constexpr neutrino::palette_stop prism[] = {
    {1, {255, 0, 0}}, {43, {255, 230, 0}}, {86, {0, 230, 40}}, {128, {0, 220, 255}},
    {170, {20, 40, 255}}, {213, {230, 0, 255}}, {255, {255, 0, 0}}};
constexpr neutrino::palette_stop ember[] = {
    {1, {0, 0, 0}}, {52, {160, 0, 24}}, {103, {255, 100, 0}}, {154, {255, 236, 150}},
    {205, {210, 50, 0}}, {255, {0, 0, 0}}};
constexpr neutrino::palette_stop glacier[] = {
    {1, {0, 0, 0}}, {52, {0, 30, 150}}, {103, {0, 170, 255}}, {154, {235, 255, 255}},
    {205, {120, 60, 220}}, {255, {0, 0, 0}}};
constexpr neutrino::palette_stop neon[] = {
    {1, {255, 0, 200}}, {43, {0, 0, 0}}, {86, {0, 255, 220}}, {128, {0, 0, 0}},
    {170, {210, 255, 0}}, {213, {0, 0, 0}}, {255, {255, 0, 200}}};
constexpr std::array <palette_theme, 4> themes{prism, ember, glacier, neon};

/// A line of a figure and its palette entry.
struct segment {
    neutrino::point from;
    neutrino::point to;
    std::uint8_t entry;
};

/// The band's entry @p n places on from its first, wrapping round: 1 for 0 and for 255.
[[nodiscard]] std::uint8_t band_entry(int n) noexcept {
    return static_cast <std::uint8_t>(band_first + (n % band_size + band_size) % band_size);
}

/// The pixel nearest (@p x, @p y) from the screen's centre, y down.
[[nodiscard]] neutrino::point at_centre(float x, float y) noexcept {
    return {static_cast <int>(euler::round(half_width + x)), static_cast <int>(euler::round(half_height + y))};
}

/// The pixel nearest radius @p r at angle @p a about the screen's centre, clockwise from the right.
[[nodiscard]] neutrino::point polar(float r, float a) noexcept {
    const auto [s, c] = euler::sincos(a);
    return at_centre(r * c, r * s);
}

/// The pixel nearest where the ray from (@p x, @p y) at angle @p a, clockwise from the right,
/// leaves the screen.
[[nodiscard]] neutrino::point border_hit(float x, float y, float a) noexcept {
    const auto [s, c] = euler::sincos(a);
    float reach = static_cast <float>(right + bottom);  // longer than the screen's diagonal
    if (c > 0.0f) {
        reach = euler::min(reach, (static_cast <float>(right) - x) / c);
    } else if (c < 0.0f) {
        reach = euler::min(reach, -x / c);
    }
    if (s > 0.0f) {
        reach = euler::min(reach, (static_cast <float>(bottom) - y) / s);
    } else if (s < 0.0f) {
        reach = euler::min(reach, -y / s);
    }
    return {static_cast <int>(euler::round(x + reach * c)), static_cast <int>(euler::round(y + reach * s))};
}

/// The ring's pixel for (@p u, @p v) in tiles: angle u·2π/17 and radius 15·e^(v·2π/17), so a
/// tile is as deep as it is wide.
[[nodiscard]] neutrino::point ring_pixel(float u, float v) noexcept {
    return polar(ring_inner * euler::exp(v * ring_tile), u * ring_tile);
}

/**
 * @brief Line art of one-pixel lines, drawn once, then coloured by a turning palette so that the
 *        colour streams along the lines.
 *
 * A figure is a list of lines in the order of its sweep, each in an entry of the band 1 to 255,
 * the last drawn on top of the others over a black entry 0. The canvas is cleared and the list
 * goes on over 105 retraces of 70 a second; at each retrace the band turns by the speed, one entry
 * at the start, each colour to the entry above it, so along the sweep. The figures: two hubs
 * mirrored through the centre, each with 72 rays 5° apart and half a step off the line through the
 * hubs, out to the border, the second hub's the mirror image of the first's, ray i in entry
 * 1 + 255·i/72; a ray starts where it is 2.5 pixels from its neighbours, every second one at half
 * that radius, every fourth at a quarter and every eighth at the hub, so that the rays do not crowd
 * it; a chord rosette, the point at r = 60·(1 + 0.45·cos 5φ)·(1 + 0.1·sin 15φ) joined to itself
 * turned 0.15 of a turn for 200 φ, the band once a lobe; a ribbon of 120 lines from
 * (148·cos t, 88·sin t)·(1 + 0.06·sin 8t) to (54·cos u, 70·sin u)·(1 + 0.2·cos 6u) at u = -2t, the
 * band twice round; 48 roses r = 96·s·(sin 4φ + 0.1·sin 20φ)/1.1 at s = 1 - k/48, copy k turned
 * 0.02·k rad, in entry 1 + 255·k/48; a ring of 17 by 5 tiles in each an edge out, an edge round
 * and two diamonds, mapped by ring_pixel(), its lines in 15 pieces an edge, entry
 * 1 + 15·(column + row) + the piece's number along its line; and in each quarter of the screen two
 * string-art webs of 33 strings, one from the half edges at its corner, one from the half axes at
 * the centre, both ends moving evenly, the band once over each, the centre's half a band on.
 * Entries past 255 go on from 1 again. Where two lines of the fan, the rosette, the ribbon or the
 * webs nearly meet, a black pixel whose four neighbours are lit takes its left neighbour's entry,
 * so that they merge without specks; the roses and the ring keep theirs, their moiré. The themes
 * are smooth gradients over the band. Space draws the next figure, C changes the theme, + and -
 * set the turn from 0.25 to 4 entries a retrace, and R draws the figure again.
 * The gallery's own, after an idea in Micky Handoko's Mathematical Art (Cyest Team) and Jou-Nan
 * Chen's SVGA/VESA Graph Demo.
 */
class line_art_effect final : public canvas_effect {
public:
    line_art_effect();

private:
    enum class figure : std::uint8_t { twin_fan, chord_rosette, ribbon, nested_roses, motif_ring, string_web, count };

    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// One retrace: the next of the figure's lines to show, and the band's turn.
    void retrace();
    /// The figure's lines made again and the canvas cleared to draw them.
    void start_figure();
    /// Each black pixel whose four neighbours are lit takes its left neighbour's entry: the
    /// one-pixel gaps two lines leave where they nearly meet. A pixel filled has no black
    /// neighbour, so one pass fills them all.
    void close_gaps();
    /// The theme over the band, turned as far as the band has turned, and entry 0 black.
    void apply_palette();
    void add(neutrino::point from, neutrino::point to, int n);
    void add_stroke(std::span <const tile_point> stroke, int column, int row);

    void twin_fan();
    void chord_rosette();
    void ribbon();
    void nested_roses();
    void motif_ring();
    void string_web();

    std::vector <segment> m_lines;
    std::size_t m_grown = 0;                // the retraces grown, up to grow_retraces
    std::size_t m_shown = 0;                // the lines the retraces so far have put on
    std::size_t m_drawn = 0;                // the lines on the canvas
    bool m_close_gaps = true;               // whether the figure's gaps are closed
    figure m_figure = figure::twin_fan;
    int m_theme = 0;
    float m_speed = 1.0f;                   // the band's turn, entries a retrace
    float m_turn_owed = 0.0f;               // the part of an entry not turned yet
    int m_turned = 0;                       // the band's turn from the theme, 0 to 254 entries
    retrace_clock m_steps{70};
};

line_art_effect::line_art_effect() {
    apply_palette();
    start_figure();
}

void line_art_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_figure = cycle(m_figure, figure::count);
        start_figure();
    }
    if (in.pressed(neutrino::key::r)) {
        start_figure();
    }
    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, static_cast <int>(themes.size()));
        apply_palette();
    }
    m_speed = euler::clamp(m_speed + speed_rate * delta * held_plus_minus(in), slowest, fastest);
    for (int n = m_steps.advance(neutrino::sim_duration(delta)); n > 0; --n) {
        retrace();
    }
}

void line_art_effect::draw() {
    if (m_drawn == m_shown) {
        return;
    }
    for (; m_drawn < m_shown; ++m_drawn) {
        const segment& line = m_lines[m_drawn];
        canvas().draw_line(line.from, line.to, line.entry);
    }
    if (m_close_gaps) {
        close_gaps();
    }
}

void line_art_effect::close_gaps() {
    WITH_PIXELS(canvas(), px) {
        for (int y = 1; y + 1 < px.height(); ++y) {
            const std::span <const std::uint8_t> above = px.row(y - 1);
            const std::span <std::uint8_t> row = px.row(y);
            const std::span <const std::uint8_t> below = px.row(y + 1);
            for (std::size_t x = 1; x + 1 < row.size(); ++x) {
                if (row[x] == 0 && row[x - 1] != 0 && row[x + 1] != 0 && above[x] != 0 && below[x] != 0) {
                    row[x] = row[x - 1];
                }
            }
        }
    }
}

void line_art_effect::retrace() {
    m_grown = euler::min(grow_retraces, m_grown + 1);
    m_shown = m_lines.size() * m_grown / grow_retraces;
    m_turn_owed += m_speed;
    const int whole = static_cast <int>(m_turn_owed);
    if (whole > 0) {
        m_turn_owed -= static_cast <float>(whole);
        m_turned = (m_turned + whole) % band_size;
        canvas().cycle_palette(band_first, band_last, whole);
    }
}

void line_art_effect::start_figure() {
    m_lines.clear();
    switch (m_figure) {
        case figure::twin_fan: twin_fan(); break;
        case figure::chord_rosette: chord_rosette(); break;
        case figure::ribbon: ribbon(); break;
        case figure::nested_roses: nested_roses(); break;
        case figure::motif_ring: motif_ring(); break;
        case figure::string_web: string_web(); break;
        case figure::count: break;
    }
    // The roses' and the ring's gaps are their moiré
    m_close_gaps = m_figure != figure::nested_roses && m_figure != figure::motif_ring;
    m_grown = 0;
    m_shown = 0;
    m_drawn = 0;
    canvas().clear(0);
}

void line_art_effect::apply_palette() {
    set_palette_gradient(canvas(), themes[static_cast <std::size_t>(m_theme)]);
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));
    if (m_turned != 0) {
        canvas().cycle_palette(band_first, band_last, m_turned);
    }
}

void line_art_effect::add(neutrino::point from, neutrino::point to, int n) {
    m_lines.push_back({from, to, band_entry(n)});
}

void line_art_effect::twin_fan() {
    constexpr float hub_x = 110.0f;
    constexpr float hub_y = 70.0f;
    constexpr float step = two_pi / static_cast <float>(fan_rays);
    // Half a step off the line through the hubs, no ray of one hub runs along a ray of the other
    const float axis = euler::atan2(static_cast <float>(bottom) - 2.0f * hub_y,
                                    static_cast <float>(right) - 2.0f * hub_x).value();
    // The radius where neighbouring rays are fan_apart pixels apart
    constexpr float apart = fan_apart / step;
    for (int i = 0; i < fan_rays; ++i) {
        const float a = axis + (static_cast <float>(i) + 0.5f) * step;
        // The odd rays start at that radius, every second ray at half of it, every fourth at a
        // quarter and every eighth at the hub: inside a ray's start the rays left are spacing
        // steps apart, so no two come closer than fan_apart until 3.6 pixels from the hub
        int spacing = 1;
        while (spacing < 8 && i % (2 * spacing) == 0) {
            spacing *= 2;
        }
        const float start = spacing == 8 ? 0.0f : apart / static_cast <float>(spacing);
        const auto [s, c] = euler::sincos(a);
        const neutrino::point from{static_cast <int>(euler::round(hub_x + start * c)),
                                   static_cast <int>(euler::round(hub_y + start * s))};
        const neutrino::point to = border_hit(hub_x, hub_y, a);
        const int n = i * band_size / fan_rays;
        add(from, to, n);
        add({right - from.x, bottom - from.y}, {right - to.x, bottom - to.y}, n);
    }
}

void line_art_effect::chord_rosette() {
    constexpr int points = 200;
    constexpr int lobes = 5;
    constexpr float radius = 60.0f;         // the largest r, 60·1.45·1.1, is under 96
    constexpr float turn = 0.15f * two_pi;
    for (int i = 0; i < points; ++i) {
        const float phi = two_pi * static_cast <float>(i) / static_cast <float>(points);
        const float r = radius * (1.0f + 0.45f * euler::cos(static_cast <float>(lobes) * phi))
                      * (1.0f + 0.1f * euler::sin(15.0f * phi));
        add(polar(r, phi), polar(r, phi + turn), i * lobes * band_size / points);
    }
}

void line_art_effect::ribbon() {
    constexpr int lines = 120;
    for (int i = 0; i < lines; ++i) {
        const float t = two_pi * static_cast <float>(i) / static_cast <float>(lines);
        const float u = -2.0f * t;
        const float outer = 1.0f + 0.06f * euler::sin(8.0f * t);
        const float inner = 1.0f + 0.2f * euler::cos(6.0f * u);
        add(at_centre(148.0f * outer * euler::cos(t), 88.0f * outer * euler::sin(t)),
            at_centre(54.0f * inner * euler::cos(u), 70.0f * inner * euler::sin(u)), i * 2 * band_size / lines);
    }
}

void line_art_effect::nested_roses() {
    constexpr int copies = 48;
    constexpr int points = 360;
    constexpr float radius = 96.0f;         // the tips', where sin 4φ + 0.1·sin 20φ is ±1.1
    for (int k = 0; k < copies; ++k) {
        const float scale = radius * (1.0f - static_cast <float>(k) / static_cast <float>(copies)) / 1.1f;
        const float turn = 0.02f * static_cast <float>(k);
        const auto vertex = [scale, turn](int j) {
            const float phi = two_pi * static_cast <float>(j) / static_cast <float>(points);
            return polar(scale * (euler::sin(4.0f * phi) + 0.1f * euler::sin(20.0f * phi)), phi + turn);
        };
        const int n = k * band_size / copies;
        for (int j = 0; j < points; ++j) {
            add(vertex(j), vertex(j + 1), n);
        }
    }
}

void line_art_effect::add_stroke(std::span <const tile_point> stroke, int column, int row) {
    const int offset = (column + row) * (band_size / ring_columns);
    const auto at = [column, row](tile_point from, tile_point to, int piece) {
        const float f = static_cast <float>(piece) / static_cast <float>(ring_pieces);
        return ring_pixel(static_cast <float>(column) + from.u + (to.u - from.u) * f,
                          static_cast <float>(row) + from.v + (to.v - from.v) * f);
    };
    int vertex = 0;
    for (std::size_t k = 1; k < stroke.size(); ++k) {
        for (int piece = 0; piece < ring_pieces; ++piece, ++vertex) {
            add(at(stroke[k - 1], stroke[k], piece), at(stroke[k - 1], stroke[k], piece + 1), offset + vertex);
        }
    }
}

void line_art_effect::motif_ring() {
    for (int row = 0; row < ring_rows; ++row) {
        for (int column = 0; column < ring_columns; ++column) {
            for (const std::span <const tile_point> stroke : motif) {
                add_stroke(stroke, column, row);
            }
        }
    }
    // The ring's outer edge: the edges round of the tiles past the last row
    for (int column = 0; column < ring_columns; ++column) {
        add_stroke(arc, column, ring_rows);
    }
}

void line_art_effect::string_web() {
    constexpr int strings = 32;
    struct quarter {
        float x;
        float y;
    };
    constexpr std::array <quarter, 4> corners{{{-half_width, -half_height}, {half_width, -half_height},
                                               {half_width, half_height}, {-half_width, half_height}}};
    for (int i = 0; i <= strings; ++i) {
        const float t = static_cast <float>(i) / static_cast <float>(strings);
        const int n = i * band_size / strings;
        for (const quarter& q : corners) {
            // From the top or bottom edge, the corner to its middle, to the side edge, its middle
            // to the corner; then from the horizontal axis, the centre out, to the vertical, its
            // end in
            add(at_centre(q.x * (1.0f - t), q.y), at_centre(q.x, q.y * t), n);
            add(at_centre(q.x * t, 0.0f), at_centre(0.0f, q.y * (1.0f - t)), n + band_size / 2);
        }
    }
}

const registration card{{
    .number = 63,
    .name = "Line Art",
    .summary = "Line patterns with streaming colours",
    .original_file = "the gallery's own, after Mathematical Art (1997) and SVGA/VESA Graph Demo (1994)",
    .author = "the gallery, after Micky Handoko and Jou-Nan Chen",
    .math_formula = "c(i) = 1 + i·255/N mod 255, turned an entry a retrace; r = R(1 + a·cos 5φ)(1 + b·sin 15φ)",
    .description = "Fans, chord rosettes, ribbons, nested roses, a tiled ring and string webs of one-pixel lines, "
                   "drawn once, whose palette turns so the colour streams along them.",
    .controls_hint = "Space: Figure | C: Theme | +/-: Speed | R: Redraw",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <line_art_effect>();
    }}};

} // namespace

} // namespace demoscene
