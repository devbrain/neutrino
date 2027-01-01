#include "fires.hh"
#include "../../raster/draw_picture.hh"
#include "../../runtime/turbo_pascal.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

constexpr int root_rand = 20;               // the most a burning root moves a pass, before the intensity
constexpr int decay = 5;                    // a pixel loses up to 4 a row up; below 5 it goes out
constexpr int min_y = 50;                   // the top row the flames are read from
constexpr int min_fire = 50;                // a root below it is starting to burn, at it burning
constexpr int x_start = 90;                 // the flames' first column
constexpr int x_end = 210;                  // their last
constexpr int fire_width = x_end - x_start;
constexpr int max_color = 110;              // the palette's entries of hue, the rest brightening

/// Hsi2Rgb: the colour of hue @p h, saturation @p s and intensity @p i, each component
/// trunc((1 + s·sin(h + k·2π/3))·63.999·i/2) for k of -1, 0 and 1.
dac_color hsi_to_rgb(double h, double s, double i) {
    const double t = 63.999 * i / 2;
    const auto component = [&](double shift) {
        return static_cast <int>(std::trunc((1 + s * std::sin(h + shift)) * t));
    };
    return {component(-2 * std::numbers::pi / 3), component(0), component(2 * std::numbers::pi / 3)};
}

/// MakePal: entries 1 to 109 from black through red and orange by hue, saturation and intensity;
/// from 110 each the one before with red up 2 and, at an even entry, green and blue up 1, red and
/// blue to 63 at most and green to 53.
dac_palette make_palette() {
    dac_palette pal{};
    for (int i = 1; i <= max_color; ++i) {
        pal[static_cast <std::size_t>(i)] = hsi_to_rgb(4.6 - 1.5 * i / max_color, static_cast <double>(i) / max_color,
                                                       static_cast <double>(i) / max_color);
    }
    for (int i = max_color; i <= 255; ++i) {
        dac_color c = pal[static_cast <std::size_t>(i - 1)];
        const int red = std::min(c.r + 2, 63);
        const int green = i % 2 == 0 && c.g < 53 ? c.g + 1 : c.g;
        const int blue = i % 2 == 0 && c.b < 63 ? c.b + 1 : c.b;
        pal[static_cast <std::size_t>(i)] = dac_color(red, green, blue);
    }
    return pal;
}

/// FastRand: RandSeed stepped as Random steps it, then 0 to @p range - 1 from its top 16 bits,
/// (RandSeed div 2^16)·range div 2^16. Random takes all 32, so where the low bits' share carries
/// the two differ by one.
int fast_random(turbo_pascal::random_generator& r, std::uint16_t range) {
    return static_cast <int>((r.next_seed() >> 16) * range >> 16);
}

/**
 * @brief A fire that rises pixel by pixel: each pass every pixel moves a row up, loses a random
 *        amount and drifts a column at random, over a row of roots that flare and die down.
 *
 * The fire lives in a buffer. Each pass its 121 roots are put on the bottom row, a column to the
 * left of the flames, then each pixel v from row 50 down moves a row up: below 5, or in the first
 * two or the last column, it leaves a 0; else v - FastRand(5) goes a column to the right, in
 * place or a column to the left as FastRand(3), drawn first, is 0, 1 or 2. Then the roots: a
 * match, at random one pass in 150 or on a key, sets five roots side by side to 255; a root
 * starting to burn, above 10 and below 50, grows by Random(FireIncrease), and a burning one moves
 * by Random(41) - 20 plus the intensity, to 255 at most; water at both sides puts out the roots
 * Trunc(Sqr(Random)·15) in from each end, 15 times; and each root but the ends becomes the mean
 * of itself and the two beside it, the left one already new. The buffer's rows from 50 down are
 * copied to the screen, its columns 90 to 210. Colours 1 to 109 run from black through red to
 * orange by hue, saturation and intensity, the rest brighten.
 *
 * Port notes: BURN by Frank Jan Sorensen, its main loop in assembler by Joachim Fenkes and its
 * drawing through a buffer by Stefan Goehler. The program showed its keys in text mode and
 * waited for one; here it starts as after that key, its Randomize at 12:00:00.00, and its ?,
 * which showed the keys again, is left out. Its Space threw in a match, and Space is the card's,
 * so M throws it; W throws water on ten roots, + and - set the intensity from -2 to 4, C puts
 * the roots out and 1 to 9 set the burnability, 3 wood to 67 petrol. A key held down acts once.
 */
class burn final : public screen_effect {
public:
    burn();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "p(x - FastRand(3) + 1, y - 1) = p(x, y) - FastRand(5); r(x) ← (r(x - 1) + r(x) + r(x + 1)) / 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "BURN: a fire lit by matches and put out by water, each pixel rising a row and drifting a "
               "column at random.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // The flames: each pixel from row 50 down moved a row up, dimmed and drifted.
    void move_flames();
    // The roots grown, watered at the sides and smoothed.
    void tend_roots();

    std::vector <std::uint8_t> m_page;      // the program's buffer, a screen's 320x200
    std::array <std::uint8_t, fire_width + 1> m_roots{};
    turbo_pascal::random_generator m_random;
    int m_more_fire = 1;                    // the intensity, -2 to 4
    int m_fire_increase = 3;                // the burnability: 3 wood, 67 petrol
    char m_key = '.';                       // the pass's key; '.' for none
};

burn::burn()
    : screen_effect(mode_13h),
      m_page(static_cast <std::size_t>(screen_width * screen_height)) {
    m_random.set_seed(turbo_pascal::randomize_seed(turbo_pascal::time_of_day_after(0)));
    screen().set_palette(0, std::span <const dac_color>(make_palette()));
}

void burn::keys(const neutrino::input_snapshot& in) {
    if (m_key != '.') {
        return;                             // a key no pass has read yet stays the one it reads
    }
    // One key a pass, as the program read one and emptied the buffer; of keys pressed in the same
    // pass, the first this table lists
    constexpr std::array <std::pair <neutrino::key, char>, 16> program_keys{{
        {neutrino::key::m, ' '}, {neutrino::key::w, 'W'}, {neutrino::key::equals, '+'},
        {neutrino::key::kp_plus, '+'}, {neutrino::key::minus, '-'}, {neutrino::key::kp_minus, '-'},
        {neutrino::key::c, 'C'}, {neutrino::key::num_1, '1'}, {neutrino::key::num_2, '2'},
        {neutrino::key::num_3, '3'}, {neutrino::key::num_4, '4'}, {neutrino::key::num_5, '5'},
        {neutrino::key::num_6, '6'}, {neutrino::key::num_7, '7'}, {neutrino::key::num_8, '8'},
        {neutrino::key::num_9, '9'}}};
    for (const auto& [key, key_char] : program_keys) {
        if (in.pressed(key)) {
            m_key = key_char;
            return;
        }
    }
}

void burn::frame() {
    const char key_char = std::exchange(m_key, '.');
    std::ranges::copy(m_roots, m_page.begin() + (screen_height - 1) * screen_width + x_start - 1);
    move_flames();
    if (m_random.random(150) == 0 || key_char == ' ') {
        std::fill_n(m_roots.begin() + m_random.random(x_end - x_start - 5), 5, 255);
    }
    if (key_char == '-' && m_more_fire > -2) {
        --m_more_fire;
    }
    if (key_char == '+' && m_more_fire < 4) {
        ++m_more_fire;
    }
    if (key_char == 'C') {
        m_roots.fill(0);
    }
    if (key_char == 'W') {
        for (int i = 0; i < 10; ++i) {
            m_roots[static_cast <std::size_t>(m_random.random(fire_width))] = 0;
        }
    }
    if (key_char >= '1' && key_char <= '9') {
        m_fire_increase = 3 + (key_char - '1') * (key_char - '1');
    }
    tend_roots();
    copy_rect(screen().pixels(), m_page, screen_width,
              neutrino::rect{x_start, min_y, fire_width + 1, screen_height - min_y});
}

void burn::move_flames() {
    for (int y = min_y; y < screen_height; ++y) {
        const std::size_t from = static_cast <std::size_t>(y * screen_width + x_start);
        const std::size_t to = from - screen_width;
        for (int i = 0; i <= fire_width; ++i) {
            const int left = fire_width + 1 - i;    // the pixels the row has left, this one counted
            const std::uint8_t v = m_page[from + static_cast <std::size_t>(i)];
            if (v < decay || left < 2 || left > fire_width - 1) {
                m_page[to + static_cast <std::size_t>(i)] = 0;
                continue;
            }
            const int drift = fast_random(m_random, 3) - 1;
            const int loss = fast_random(m_random, decay);
            m_page[to + static_cast <std::size_t>(i - drift)] = static_cast <std::uint8_t>(v - loss);
        }
    }
}

void burn::tend_roots() {
    for (std::uint8_t& root : m_roots) {
        int x = root;
        if (x < min_fire) {
            if (x > 10) {
                x += m_random.random(static_cast <std::uint16_t>(m_fire_increase));
            }
        } else {
            x += m_random.random(2 * root_rand + 1) - root_rand + m_more_fire;
        }
        root = static_cast <std::uint8_t>(std::min(x, 255));
    }
    for (int i = 0; i < fire_width / 8; ++i) {
        const double r = m_random.random();
        const auto x = static_cast <std::size_t>(std::trunc(r * r * fire_width / 8));
        m_roots[x] = 0;
        m_roots[static_cast <std::size_t>(fire_width) - x] = 0;
    }
    for (std::size_t i = 1; i < static_cast <std::size_t>(fire_width); ++i) {
        m_roots[i] = static_cast <std::uint8_t>((m_roots[i - 1] + m_roots[i] + m_roots[i + 1]) / 3);
    }
}

} // namespace

std::unique_ptr <effect_base> make_burn() {
    return std::make_unique <burn>();
}

} // namespace demoscene
