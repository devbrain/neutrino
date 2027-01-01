#include "../gallery/effects.hh"
#include "../geometry/sine_table.hh"
#include "../screen/display.hh"
#include "../screen/screen_effect.hh"

#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

constexpr int frame_width = 160;            // a frame of the cube
constexpr int frame_height = 100;
constexpr int frame_count = frame_height + 1;   // the frames kept, a ring
constexpr int frame_left = 80;              // the frames' place on the screen
constexpr int frame_top = 50;
constexpr int box = 89;                     // the cube's half side
constexpr int distance = 800;               // the viewer's, from the cube's centre
constexpr int no_x = -32768;                // a row's end no edge has set

/// A corner of the cube.
struct corner {
    int x = 0;
    int y = 0;
    int z = 0;
};

/// A corner turned and projected: its place in the frame.
struct shown_corner {
    int x = 0;
    int y = 0;
};

/// The x of a face's two edges on a row, in the order the edges set them.
struct row_ends {
    int first = no_x;
    int second = no_x;
};

constexpr std::array <corner, 8> corners{{
    {box, box, -box}, {-box, box, -box}, {-box, -box, -box}, {box, -box, -box},
    {box, box, box}, {-box, box, box}, {-box, -box, box}, {box, -box, box}}};

// Each face's corners, in order around it
constexpr std::array <std::array <int, 4>, 6> faces{{
    {3, 2, 1, 0}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}};

/// The program's product of a coordinate and a sine of 32767: the product's bits from 15 up,
/// floored.
int times(int v, int sine) {
    return v * sine >> 15;
}

/**
 * @brief RUBBER2 by Bjarke Viksoe (1994): a turning cube whose screen rows are the cube as it was
 *        at different times, so that it wobbles like jelly.
 *
 * Each pass the program draws the cube into a frame of 160x100, one of a ring of 101, and shows the
 * ring on the screen's rows 50 to 149, pixels 80 to 239: row 0 from this pass's frame and row y
 * from the frame drawn 101 − y passes before, so from row 2 down each row shows the cube a pass
 * later than the one above it. Pass n + 1 turns the cube's corners, at ±89, about z, x and y by 2n,
 * −2n and n of 1024 a turn, in 16-bit fixed point, each product of a coordinate and a sine of 32767
 * floored to its bits from 15 up. Then it projects them, x·256 / (z + 800) + 80 and y·256 / (z +
 * 800) + 50, truncated. A face is drawn when A = (p₁ − p₂) × (p₃ − p₂), of its first three corners,
 * is above 0, with light 1 + ⌊A/70⌋: an edge, top row in and bottom row out, gives each of its rows
 * the x of its top end plus k times its step in 16.16 fixed point, floored, the step ⌊65536/h⌋·(Δx
 * + 1) for h rows, (Δx + 1)·32767 for two; a row from the lesser of its two x up to the greater,
 * out, goes from colour light up, one a pixel, in a palette of greens, up from black at 0, down
 * from 64 and up again from 128, its 0 a dark blue. Over the 1024 passes the turn takes to repeat,
 * a face's rows are under 100 pixels and its light under 60, so the colours stay under 160. Its
 * timer handler waited for a retrace after its seventh tick of 2.19 ms and set the timer again,
 * which ticks at once, so the seventh came 13.1 ms on, before the next retrace of a 70 Hz display:
 * a pass a retrace. It copied the rows into the page on show, after the retrace, so on a slow PC
 * the beam could overtake the copy and show rows of the pass before last; here each pass shows
 * whole. It kept each frame in four planes, as the screen; kept in rows here, its pixels are the
 * same. It needed BP7's protected mode for the frames' 1.6 MB. The program ran until a key, read
 * after each pass once let go; Enter, let go, ends it after the next pass, and it starts again.
 */
class rubber_vector_effect final : public screen_effect {
public:
    rubber_vector_effect();

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    // The program from its start: the screen cleared, the palette set, the frames black, the
    // angles 0
    void start();
    void pass();
    void add_edge(shown_corner from, shown_corner to);
    void fill_face(std::vector <std::uint8_t>& frame, int light);

    std::array <int, 1280> m_sine{};        // sine of 32767, 1024 a turn, and a quarter more for the cosines
    std::vector <std::vector <std::uint8_t>> m_frames;
    std::array <row_ends, frame_height> m_rows{};
    int m_min_y = 0;
    int m_max_y = 0;
    int m_pass = 0;                         // n, the turn repeating after 1024
    int m_current = 0;                      // the frame this pass draws
    bool m_let_go = false;                  // Enter let go, read after the next pass
    bool m_ending = false;                  // it ended after that pass: it starts again
};

rubber_vector_effect::rubber_vector_effect()
    : screen_effect(mode_13h) {
    fill_sine_table(m_sine, {.amplitude = 32767, .period = 1024});
    start();
}

void rubber_vector_effect::start() {
    new_screen();
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, dac_color(0, i, 0));
    }
    for (int i = 64; i < 128; ++i) {
        screen().set_palette_color(i, dac_color(0, 127 - i, 0));
    }
    // 192's 64 kept to the DAC's 6 bits: 0
    for (int i = 128; i <= 192; ++i) {
        screen().set_palette_color(i, dac_color(0, i - 128, 0));
    }
    screen().set_palette_color(0, dac_color(2, 4, 8));
    m_frames.assign(frame_count, std::vector <std::uint8_t>(frame_width * frame_height, 0));
    m_pass = 0;
    m_current = 0;
    m_let_go = false;
    m_ending = false;
}

void rubber_vector_effect::keys(const neutrino::input_snapshot& in) {
    if (in.released(neutrino::key::return_key)) {
        m_let_go = true;
    }
}

void rubber_vector_effect::frame() {
    if (m_ending) {
        start();
        return;
    }
    pass();
    m_ending = m_let_go;
}

void rubber_vector_effect::pass() {
    std::vector <std::uint8_t>& frame = m_frames[static_cast <std::size_t>(m_current)];
    std::ranges::fill(frame, std::uint8_t{0});
    const auto sine = [this](int angle) { return m_sine[static_cast <std::size_t>(angle)]; };
    const int a1 = (2 * m_pass) & 1023;
    const int a2 = (-2 * m_pass) & 1023;
    const int a3 = m_pass;
    m_pass = (m_pass + 1) & 1023;
    std::array <shown_corner, 8> shown{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const corner c = corners[i];
        const int x1 = times(c.x, sine(a1 + 256)) - times(c.y, sine(a1));
        const int y1 = times(c.x, sine(a1)) + times(c.y, sine(a1 + 256));
        const int y2 = times(y1, sine(a2 + 256)) - times(c.z, sine(a2));
        const int z2 = times(y1, sine(a2)) + times(c.z, sine(a2 + 256));
        const int x3 = times(x1, sine(a3 + 256)) - times(z2, sine(a3));
        const int z3 = times(x1, sine(a3)) + times(z2, sine(a3 + 256));
        const int depth = z3 + distance;
        shown[i] = {x3 * 256 / depth + frame_width / 2, y2 * 256 / depth + frame_height / 2};
    }
    for (const auto& f : faces) {
        const shown_corner p1 = shown[static_cast <std::size_t>(f[0])];
        const shown_corner p2 = shown[static_cast <std::size_t>(f[1])];
        const shown_corner p3 = shown[static_cast <std::size_t>(f[2])];
        const int area = (p1.x - p2.x) * (p3.y - p2.y) - (p1.y - p2.y) * (p3.x - p2.x);
        if (area <= 0) {
            continue;
        }
        m_rows.fill(row_ends{});
        m_min_y = 200;
        m_max_y = 0;
        for (std::size_t k = 0; k < 4; ++k) {
            add_edge(shown[static_cast <std::size_t>(f[k])], shown[static_cast <std::size_t>(f[(k + 1) % 4])]);
        }
        fill_face(frame, area / 70 + 1);
    }
    for (int y = 0; y < frame_height; ++y) {
        const std::vector <std::uint8_t>& from = m_frames[static_cast <std::size_t>((m_current + y) % frame_count)];
        std::ranges::copy(std::span(from).subspan(static_cast <std::size_t>(y * frame_width), frame_width),
                          screen().row(frame_top + y).subspan(frame_left).begin());
    }
    m_current = (m_current + 1) % frame_count;
}

void rubber_vector_effect::add_edge(shown_corner from, shown_corner to) {
    shown_corner top = to;
    shown_corner bottom = from;
    if (top.y > bottom.y) {
        std::swap(top, bottom);
    }
    m_min_y = std::min(m_min_y, top.y);
    m_max_y = std::max(m_max_y, bottom.y);
    const int rows = bottom.y - top.y;
    if (rows == 0) {
        return;
    }
    const int across = bottom.x - top.x + 1;
    const std::int32_t step = rows == 2 ? across * 0x7fff : 65536 / rows * across;
    std::int32_t x = top.x * 65536;
    for (int k = 0; k < rows; ++k) {
        row_ends& ends = m_rows[static_cast <std::size_t>(top.y + k)];
        (ends.first == no_x ? ends.first : ends.second) = x >> 16;
        x += step;
    }
}

void rubber_vector_effect::fill_face(std::vector <std::uint8_t>& frame, int light) {
    for (int y = m_min_y; y < m_max_y; ++y) {
        const row_ends ends = m_rows[static_cast <std::size_t>(y)];
        const int from = std::min(ends.first, ends.second);
        const int to = std::max(ends.first, ends.second);
        // A row one edge set has its other end at -32768, and its width wraps below 0, in 16 bits
        const auto width = static_cast <std::int16_t>(to - from);
        if (width <= 0 || width >= frame_width) {
            continue;
        }
        for (int x = from; x < to; ++x) {
            frame[static_cast <std::size_t>(y * frame_width + x)] = static_cast <std::uint8_t>(light + x - from);
        }
    }
}

const registration card{{
    .number = 61,
    .name = "Rubber Vector",
    .summary = "A cube wobbling like jelly",
    .original_file = "RUBBER2.PAS (Bjarke Viksoe, 1994)",
    .author = "Bjarke Viksoe",
    .math_formula = "window row y = frame row y of the pass (101 - y) mod 101 before; "
                    "colour = 1 + floor(A/70) + (x - x_left)",
    .description = "A turning green cube that wobbles like jelly: below the top two rows, each screen row shows the "
                   "cube a pass later than the row above it.",
    .controls_hint = "Enter: a Key",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <rubber_vector_effect>();
    }}};

} // namespace

} // namespace demoscene
