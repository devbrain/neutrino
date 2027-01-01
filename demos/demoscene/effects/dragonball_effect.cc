#include "../gallery/effects.hh"
#include "../geometry/fixed16.hh"
#include "../geometry/sine_table.hh"
#include "../raster/lines.hh"
#include "../runtime/turbo_pascal.hh"
#include "../runtime/x86_conversion.hh"
#include "../screen/display.hh"
#include "../screen/screen_effect.hh"

#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <utility>

namespace demoscene {

namespace {

constexpr int spike_count = 1024;           // MaxLines: the spikes the program makes
constexpr int opening = 379;                // the passes that grow the ball before the keys work
constexpr std::int32_t one = 65536;         // 1 in the program's 16.16 fixed point
constexpr std::int32_t depth = 30 * one;    // ZOffs: the ball's distance
constexpr int centre_x = 159;               // XOffs and YOffs: where the projection centres
constexpr int centre_y = 99;
constexpr std::size_t key_buffer = 15;      // the keys the BIOS's buffer holds

/// A spike's end: where it is made, where it is turned to, and where it shows.
struct spike_end {
    fixed_vector made;
    fixed_vector turned;
    neutrino::point shown;
};

/// A row of the ball's disc: its first pixel and its pixels.
struct disc_row {
    int first = 0;
    int count = 0;
};

/**
 * @brief A dragonball: spikes about a flat disc, turning in 3D, the far ones added into the
 *        pixels, so they show through the disc as through glass.
 *
 * The 1024 spikes come from random points in a cube from -6 to 6: a spike's outer end is its point
 * brought to length 1, its inner end the point divided by 1.5 times its length. Each pass clears a
 * buffer, turns the first Paint + 1 spikes by one angle a about all three axes, a going up a 512th
 * of a turn a pass, and puts each end at (159, 99) + d·(x, y)/(z + 30), d the focal length. The
 * disc, which is not turned, is a circle of radius r filled row by row in colour 1 with an edge
 * pixel of 31 at each end. Then the spikes are drawn as lines: a near one, its outer end at z 0 or
 * less, in colour 2, purple, over the disc; a far one adds 2 to each pixel it crosses, so it is
 * purple on black, the lighter colour 3 over the disc, and 5 where two cross there. For the first
 * 379 passes d grows by 8 while under 2950 and r by 1 every 7th pass to 54, so the ball grows and
 * comes nearer; then the keys work. The buffer is copied to the screen.
 *
 * Port notes: BALL.PAS by Daniel Vollmer (1996), after the ball of Kefrens' Desert Dreams. Its
 * fixed point is MATH.ASM's, after Tigerturtle's (Christian Schmidt): a product keeps bits 16
 * to 47, a quotient rounds toward 0, and a square root is at most 8 of Newton's steps from the
 * number itself. a runs from 0 to 510 and back to 0; a disc of radius 1 is one pixel of colour 1;
 * the lines walk 16-bit screen offsets by Bresenham's rule, a pixel off the right edge the next
 * row's left. + and - draw one spike more or fewer, from 64 up to 1024 and down to 1; . and ,
 * move the ball nearer or farther by 8: . grows the disc on every 7th of the . and , keys
 * together, and , shrinks it when read on a pass whose number is a multiple of 7. The program
 * read a key a pass from the BIOS's buffer of 15, so keys pressed while the ball grew wait;
 * keys other than its own are not counted, and a key held counts once, where the BIOS repeated
 * it. Its Randomize reads 12:00:00.00.
 */
class dragonball_effect final : public screen_effect {
public:
    dragonball_effect();

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    void make_spikes();
    void draw();
    void turn(int angle);
    void draw_disc();

    std::array <std::int32_t, 512> m_sin{};
    std::array <std::int32_t, 512> m_cos{};
    fixed_matrix m_turn{};                  // Drehmatrix
    std::array <spike_end, 2 * spike_count> m_ends{};
    std::array <disc_row, 200> m_disc{};    // X_Data, kept from pass to pass as the program kept it
    int m_min_y = 0;
    int m_max_y = 0;
    std::array <std::uint8_t, 65536> m_page{};  // VScreen, its 64000 shown
    turbo_pascal::random_generator m_random;
    std::deque <char> m_keys;               // keys waiting in the BIOS's buffer
    int m_angle = 0;                        // AngleX
    int m_paint = 63;                       // Paint: the last spike drawn
    std::int32_t m_focal_length = 1;        // dist
    int m_disc_radius = 1;                  // rad
    std::int32_t m_passes_drawn = 0;        // Pics, the passes drawn
    std::int32_t m_counter = 0;
    int m_pass = 0;
};

dragonball_effect::dragonball_effect()
    : screen_effect(mode_13h) {
    fill_sine_table(m_sin, {.amplitude = 65535});
    fill_sine_table(m_cos, {.amplitude = 65535, .shape = wave::cosine});
    m_random.set_seed(turbo_pascal::randomize_seed(turbo_pascal::time_of_day_after(0)));
    make_spikes();
    screen().set_palette_color(1, dac_color(20, 40, 35));
    screen().set_palette_color(2, dac_color(40, 0, 40));
    screen().set_palette_color(3, dac_color(30, 45, 45));
    for (int c = 4; c <= 30; ++c) {
        screen().set_palette_color(c, dac_color(40, 0, 40));
    }
    screen().set_palette_color(5, dac_color(40, 55, 55));
    screen().set_palette_color(31, dac_color(10, 20, 20));
    for (int c = 32; c <= 63; ++c) {
        screen().set_palette_color(c, dac_color(35, 22, 43));
    }
}

void dragonball_effect::make_spikes() {
    const auto random_coordinate = [this] {
        return static_cast <std::int32_t>(m_random.random(65535)) * 12 - 6 * 65535;
    };
    const auto length = [](const fixed_vector& p) {
        return fixed_sqrt(x86_sum(x86_sum(fixed_square(p.x), fixed_square(p.y)), fixed_square(p.z)));
    };
    const auto shrunk = [](const fixed_vector& p, std::int32_t by) {
        return by == 0 ? fixed_vector{}
                       : fixed_vector{fixed_divide(p.x, by), fixed_divide(p.y, by), fixed_divide(p.z, by)};
    };
    for (std::size_t c = 0; c < spike_count; ++c) {
        fixed_vector p;
        p.x = random_coordinate();
        p.y = random_coordinate();
        p.z = random_coordinate();
        // the inner end two thirds of the way out, the outer on the unit sphere
        m_ends[2 * c + 1].made = shrunk(p, static_cast <std::int32_t>(std::lround(length(p) * 1.5)));
        m_ends[2 * c].made = shrunk(p, length(p));
    }
}

void dragonball_effect::keys(const neutrino::input_snapshot& in) {
    constexpr std::array <std::pair <neutrino::key, char>, 6> table{{
        {neutrino::key::equals, '+'}, {neutrino::key::kp_plus, '+'}, {neutrino::key::minus, '-'},
        {neutrino::key::kp_minus, '-'}, {neutrino::key::comma, ','}, {neutrino::key::period, '.'}}};
    for (const auto& [k, ch] : table) {
        if (in.pressed(k) && m_keys.size() < key_buffer) {
            m_keys.push_back(ch);
        }
    }
}

void dragonball_effect::turn(int angle) {
    // SetzeMatrix(a, a, a)
    const fixed_angle a{m_sin[static_cast <std::size_t>(angle)], m_cos[static_cast <std::size_t>(angle)]};
    m_turn = fixed_turn(a, a, a);
}

void dragonball_effect::draw_disc() {
    // DrawCircle(160, 100, rad): the midpoint walk, each step setting four rows' first pixels,
    // then their counts from the first pixels as set, so a row set twice mixes the two
    constexpr int x = 160;
    constexpr int y = 100;
    const int r = m_disc_radius;
    int circle_x = 0;
    int circle_y = r;
    m_min_y = y - r + 1;
    m_max_y = y + r - 1;
    const auto row = [this](int at) -> disc_row& { return m_disc[static_cast <std::size_t>(at)]; };
    do {
        const int error_across = (circle_x + 1) * (circle_x + 1) + circle_y * circle_y - r * r;
        const int error_diagonal = (circle_x + 1) * (circle_x + 1) + (circle_y - 1) * (circle_y - 1) - r * r;
        ++circle_x;
        if (error_across + error_diagonal > 0) {
            --circle_y;
        }
        row(y - circle_y + 1).first = x - circle_x + 1;
        row(y + circle_y - 1).first = x - circle_x + 1;
        row(y - circle_x + 1).first = x - circle_y + 1;
        row(y + circle_x - 1).first = x - circle_y + 1;
        row(y - circle_y + 1).count = x + circle_x - 1 - row(y - circle_y + 1).first + 1;
        row(y - circle_x + 1).count = x + circle_y - 1 - row(y - circle_x + 1).first + 1;
        row(y + circle_y - 1).count = x + circle_x - 1 - row(y + circle_y - 1).first + 1;
        row(y + circle_x - 1).count = x + circle_y - 1 - row(y + circle_x - 1).first + 1;
    } while (circle_x < circle_y);
}

void dragonball_effect::draw() {
    // cls: the shown part cleared, the rest kept
    std::fill_n(m_page.begin(), screen_pixel_count, std::uint8_t{0});
    turn(m_angle);
    const auto ends = static_cast <std::size_t>(2 * (m_paint + 1));
    // RotierePunkte
    for (std::size_t i = 0; i < ends; ++i) {
        m_ends[i].turned = fixed_rotate(m_turn, m_ends[i].made);
    }
    // TransPunkte: x·dist / (z + 30), rounded toward 0, plus the centre, in 16 bits
    for (std::size_t i = 0; i < ends; ++i) {
        const fixed_vector& t = m_ends[i].turned;
        const std::int64_t z = static_cast <std::int64_t>(t.z) + depth;
        const auto shown = [&](std::int32_t v, int centre) {
            return static_cast <int>(static_cast <std::int16_t>(
                static_cast <std::uint16_t>(static_cast <std::int64_t>(v) * m_focal_length / z + centre)));
        };
        m_ends[i].shown = {shown(t.x, centre_x), shown(t.y, centre_y)};
    }
    draw_disc();
    if (m_disc_radius > 1) {
        // fillcircle: each row's span in colour 1, an edge pixel of 31 at either end, the span's
        // pixels an even number, as the routine stores words
        for (int y = m_min_y; y <= m_max_y; ++y) {
            const disc_row& r = m_disc[static_cast <std::size_t>(y)];
            const auto at = static_cast <std::uint16_t>(y * screen_width + r.first);
            m_page[static_cast <std::uint16_t>(at - 1)] = 31;
            const int pixels = (static_cast <std::uint16_t>(r.count) >> 1) * 2;
            for (int k = 0; k < pixels; ++k) {
                m_page[static_cast <std::uint16_t>(at + k)] = 1;
            }
            m_page[static_cast <std::uint16_t>(at + pixels)] = 31;
        }
    } else {
        m_page[99 * screen_width + 159] = 1;
    }
    // The spikes: a far one adds 2 to what it crosses, so it shows through the disc; a near one
    // is drawn over it. Line and IncLine walk 16-bit offsets y·320 + x by Bresenham's rule, Zingl's
    // pixels on lines this short, a pixel off the right edge the next row's left
    for (std::size_t c = 0; c < static_cast <std::size_t>(m_paint + 1); ++c) {
        const spike_end& a = m_ends[2 * c];
        const spike_end& b = m_ends[2 * c + 1];
        const bool behind = a.turned.z > 0;
        for (const auto p : bresenham_line_pixels(a.shown, b.shown)) {
            const auto at = static_cast <std::uint16_t>(p.y() * screen_width + p.x());
            m_page[at] = behind ? static_cast <std::uint8_t>(m_page[at] + 2) : std::uint8_t{2};
        }
    }
    std::copy_n(m_page.begin(), screen_pixel_count, screen().pixels().begin());
    m_angle = (m_angle + 1) % 511;
}

void dragonball_effect::frame() {
    draw();
    if (m_pass < opening) {
        // for Pics := 0 to 378: the ball grows and comes nearer
        m_passes_drawn = m_pass;
        if (m_focal_length < 2950) {
            m_focal_length += 8;
        }
        if (m_passes_drawn % 7 == 0 && m_disc_radius < 54) {
            ++m_disc_radius;
        }
        ++m_pass;
        return;
    }
    ++m_passes_drawn;
    if (m_keys.empty()) {
        return;
    }
    const char ch = m_keys.front();
    m_keys.pop_front();
    switch (ch) {
        case '+':
            if (m_paint < spike_count - 1) {
                ++m_paint;
            }
            break;
        case '-':
            if (m_paint >= 1) {
                --m_paint;
            }
            break;
        case ',':
            ++m_counter;
            if (m_focal_length > 8) {
                m_focal_length -= 8;
            }
            if (m_passes_drawn % 7 == 0 && m_disc_radius > 1) {
                --m_disc_radius;
            }
            break;
        default:
            ++m_counter;
            if (m_focal_length < 2950) {
                m_focal_length += 8;
            }
            if (m_counter % 7 == 0 && m_disc_radius < 54) {
                ++m_disc_radius;
            }
            break;
    }
}

const registration card{{
    .number = 59,
    .name = "Dragonball",
    .summary = "A spiky ball turning, seen through glass",
    .original_file = "BALL.PAS (Daniel Vollmer, 1996)",
    .author = "Daniel Vollmer, after Kefrens' Desert Dreams; math routines after Tigerturtle",
    .math_formula = "p' = R(a, a, a)·p, (x, y) = (159, 99) + dist·(p'_x, p'_y) / (p'_z + 30); a far spike adds 2 "
                    "to each pixel",
    .description = "A dragonball: spikes turning about a disc, 64 of its 1024 at first, the far ones seen through it "
                   "as through glass, the ball growing and coming nearer before the keys work.",
    .controls_hint = "+/-: More/Fewer Spikes | ./,: Nearer/Farther",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <dragonball_effect>();
    }}};

} // namespace

} // namespace demoscene
