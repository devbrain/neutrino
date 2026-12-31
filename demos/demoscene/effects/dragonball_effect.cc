#include "../gallery/effects.hh"
#include "../geometry/sine_table.hh"
#include "../raster/lines.hh"
#include "../runtime/turbo_pascal.hh"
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

// MATH.ASM's 16.16 fixed point, as its 386 code works it out

/// LMul: bits 16 to 47 of the 64-bit product.
[[nodiscard]] std::int32_t fixed_multiply(std::int32_t a, std::int32_t b) noexcept {
    return static_cast <std::int32_t>(static_cast <std::int64_t>(a) * b >> 16);
}

/// LDiv: a shifted up 16 bits over b, rounded toward 0.
[[nodiscard]] std::int32_t fixed_divide(std::int32_t a, std::int32_t b) noexcept {
    return static_cast <std::int32_t>((static_cast <std::int64_t>(a) << 16) / b);
}

/// LSqrt: Newton's steps from a itself, at most 8, until the quotient is the guess.
[[nodiscard]] std::int32_t fixed_sqrt(std::int32_t a) noexcept {
    if (a == 0) {
        return 0;
    }
    std::int32_t guess = a;
    for (int steps = 8;;) {
        const auto quotient = static_cast <std::int32_t>(
            (static_cast <std::int64_t>(static_cast <std::uint32_t>(a)) << 16) / guess);
        if (quotient == guess) {
            return quotient;
        }
        guess = static_cast <std::int32_t>(static_cast <std::uint32_t>(quotient + guess) >> 1);
        if (--steps == 0) {
            return guess;
        }
    }
}

/// LQuad: a squared, as LMul.
[[nodiscard]] std::int32_t fixed_square(std::int32_t a) noexcept {
    return fixed_multiply(a, a);
}

struct point3 {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;
};

/// A spike's end: where it is made, where it is turned to, and where it shows.
struct spike_end {
    point3 made;
    point3 turned;
    neutrino::point shown;
};

/// A row of the ball's disc: its first pixel and its pixels.
struct disc_row {
    int first = 0;
    int count = 0;
};

/**
 * @brief BALL by Daniel Vollmer (1996): a dragonball, after the one in Kefrens' Desert Dreams:
 *        spikes about a disc, turning, the far ones seen through it.
 *
 * The program makes 1024 spikes from Random: a point of three coordinates from -6 to 6 in 16.16
 * fixed point, the spike's outer end that point brought to length 1 and its inner end to 2/3,
 * dividing by the length times 1.5, rounded. Each pass, in mode 13h on a buffer copied to the
 * screen at a retrace, it turns the first Paint + 1 spikes by one angle a about all three axes, a
 * going up a 512th of a turn a pass, from 0 to 510 and back to 0, and puts each end at (159, 99)
 * plus x and y times dist over z + 30, rounded toward 0. It draws the disc, a circle of radius rad
 * by the midpoint rule, each row in colour 1 between pixels of 31, or for rad 1 a pixel of 1, then
 * the spikes by Bresenham's rule on 16-bit screen offsets, which on lines shorter than 16384
 * pixels walks Zingl's pixels: a near one, z 0 or less, in colour 2, purple, and a far one adding
 * 2 to each pixel it crosses, so over the disc it shows lighter, in colour 3, and where two cross
 * there in 5. Its fixed point is MATH.ASM's, after Tigerturtle's (Christian Schmidt): a product
 * keeps bits 16 to 47, a quotient rounds toward 0, and a square root is at most 8 of Newton's
 * steps from the number itself. For 379 passes dist grows by 8 while under 2950 and rad by 1 every
 * 7th pass to 54; then + and - give the spikes drawn one more or fewer, from 64 up to 1024 and
 * down to 1, and . and , move the ball nearer or farther by 8: . grows the disc on every 7th of
 * the . and , keys together, and , shrinks it when read on a pass whose number is a multiple of 7.
 * The program read a key a pass, from the BIOS's buffer of 15, so keys pressed while the ball grew
 * wait; keys other than its own are not counted here, and a key held counts once, where the BIOS
 * repeated it. Its Randomize reads 12:00:00.00. Its sines are Reals; here they are doubles, which
 * round the same, as none comes within 10^-4 of a half. It waited for a retrace before each copy;
 * here a pass takes a retrace. The program ran until Esc; here it runs until the card is left.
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
    std::array <std::array <std::int32_t, 3>, 3> m_turn{};      // Drehmatrix
    std::array <spike_end, 2 * spike_count> m_ends{};
    std::array <disc_row, 200> m_disc{};    // X_Data, kept from pass to pass as the program kept it
    int m_min_y = 0;
    int m_max_y = 0;
    std::array <std::uint8_t, 65536> m_page{};  // VScreen, its 64000 shown
    turbo_pascal::random_generator m_random;
    std::deque <char> m_keys;               // keys waiting in the BIOS's buffer
    int m_angle = 0;                        // AngleX
    int m_paint = 63;                       // Paint: the last spike drawn
    std::int32_t m_dist = 1;
    int m_radius = 1;                       // rad
    std::int32_t m_pics = 0;                // Pics, the passes drawn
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
    const auto length = [](const point3& p) {
        return fixed_sqrt(fixed_square(p.x) + fixed_square(p.y) + fixed_square(p.z));
    };
    const auto shrunk = [](const point3& p, std::int32_t by) {
        return by == 0 ? point3{} : point3{fixed_divide(p.x, by), fixed_divide(p.y, by), fixed_divide(p.z, by)};
    };
    for (std::size_t c = 0; c < spike_count; ++c) {
        point3 p;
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
    const std::int32_t sa = m_sin[static_cast <std::size_t>(angle)];
    const std::int32_t ca = m_cos[static_cast <std::size_t>(angle)];
    const std::int32_t sb = sa;
    const std::int32_t cb = ca;
    const std::int32_t sc = sa;
    const std::int32_t cc = ca;
    const std::int32_t sbcc = fixed_multiply(sb, cc);
    const std::int32_t sbsc = fixed_multiply(sb, sc);
    m_turn[0] = {fixed_multiply(cb, cc), fixed_multiply(sa, sbcc) - fixed_multiply(ca, sc),
                 fixed_multiply(ca, sbcc) + fixed_multiply(sa, sc)};
    m_turn[1] = {fixed_multiply(cb, sc), fixed_multiply(sa, sbsc) + fixed_multiply(ca, cc),
                 fixed_multiply(ca, sbsc) - fixed_multiply(sa, cc)};
    m_turn[2] = {-sb, fixed_multiply(sa, cb), fixed_multiply(ca, cb)};
}

void dragonball_effect::draw_disc() {
    // DrawCircle(160, 100, rad): the midpoint walk, each step setting four rows' first pixels,
    // then their counts from the first pixels as set, so a row set twice mixes the two
    constexpr int x = 160;
    constexpr int y = 100;
    const int r = m_radius;
    int xs = 0;
    int ys = r;
    m_min_y = y - r + 1;
    m_max_y = y + r - 1;
    const auto row = [this](int at) -> disc_row& { return m_disc[static_cast <std::size_t>(at)]; };
    do {
        const int da = (xs + 1) * (xs + 1) + ys * ys - r * r;
        const int db = (xs + 1) * (xs + 1) + (ys - 1) * (ys - 1) - r * r;
        ++xs;
        if (da + db > 0) {
            --ys;
        }
        row(y - ys + 1).first = x - xs + 1;
        row(y + ys - 1).first = x - xs + 1;
        row(y - xs + 1).first = x - ys + 1;
        row(y + xs - 1).first = x - ys + 1;
        row(y - ys + 1).count = x + xs - 1 - row(y - ys + 1).first + 1;
        row(y - xs + 1).count = x + ys - 1 - row(y - xs + 1).first + 1;
        row(y + ys - 1).count = x + xs - 1 - row(y + ys - 1).first + 1;
        row(y + xs - 1).count = x + ys - 1 - row(y + xs - 1).first + 1;
    } while (xs < ys);
}

void dragonball_effect::draw() {
    // cls: the shown part cleared, the rest kept
    std::fill_n(m_page.begin(), screen_pixel_count, std::uint8_t{0});
    turn(m_angle);
    const auto ends = static_cast <std::size_t>(2 * (m_paint + 1));
    // RotierePunkte: each product's bits 16 to 47, summed
    for (std::size_t i = 0; i < ends; ++i) {
        const point3& p = m_ends[i].made;
        const auto row = [&p](const std::array <std::int32_t, 3>& m) {
            return static_cast <std::int32_t>(static_cast <std::uint32_t>(fixed_multiply(p.x, m[0])) +
                                              static_cast <std::uint32_t>(fixed_multiply(p.y, m[1])) +
                                              static_cast <std::uint32_t>(fixed_multiply(p.z, m[2])));
        };
        m_ends[i].turned = {row(m_turn[0]), row(m_turn[1]), row(m_turn[2])};
    }
    // TransPunkte: x·dist / (z + 30), rounded toward 0, plus the centre, in 16 bits
    for (std::size_t i = 0; i < ends; ++i) {
        const point3& t = m_ends[i].turned;
        const std::int64_t z = static_cast <std::int64_t>(t.z) + depth;
        const auto shown = [&](std::int32_t v, int centre) {
            return static_cast <int>(static_cast <std::int16_t>(
                static_cast <std::uint16_t>(static_cast <std::int64_t>(v) * m_dist / z + centre)));
        };
        m_ends[i].shown = {shown(t.x, centre_x), shown(t.y, centre_y)};
    }
    draw_disc();
    if (m_radius > 1) {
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
        for (const auto p : zingl_line_pixels(a.shown, b.shown)) {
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
        m_pics = m_pass;
        if (m_dist < 2950) {
            m_dist += 8;
        }
        if (m_pics % 7 == 0 && m_radius < 54) {
            ++m_radius;
        }
        ++m_pass;
        return;
    }
    ++m_pics;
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
            if (m_dist > 8) {
                m_dist -= 8;
            }
            if (m_pics % 7 == 0 && m_radius > 1) {
                --m_radius;
            }
            break;
        default:
            ++m_counter;
            if (m_dist < 2950) {
                m_dist += 8;
            }
            if (m_counter % 7 == 0 && m_radius < 54) {
                ++m_radius;
            }
            break;
    }
}

const registration card{{
    .number = 59,
    .name = "Dragonball",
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
