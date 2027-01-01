#include "plasmas.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/scene/base_scene.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/// SINE.INC: the program's sine, about 127 + 127·sin(2πi/256), as its author typed it in.
constexpr std::array <std::uint8_t, 256> sine_table{
    127, 131, 134, 137, 140, 144, 147, 150, 153, 156, 158, 162, 165, 168, 171, 174,
    177, 180, 182, 185, 187, 191, 194, 196, 199, 201, 204, 206, 209, 211, 213, 216,
    218, 220, 222, 224, 226, 228, 230, 232, 233, 236, 237, 239, 240, 242, 243, 244,
    246, 247, 247, 249, 250, 251, 251, 252, 253, 253, 254, 254, 253, 255, 255, 255,
    255, 255, 255, 255, 254, 254, 252, 253, 252, 252, 251, 250, 249, 248, 247, 246,
    244, 244, 242, 241, 240, 238, 236, 235, 233, 231, 228, 227, 225, 223, 221, 219,
    217, 215, 212, 210, 207, 205, 203, 200, 197, 195, 192, 189, 187, 184, 180, 178,
    175, 172, 169, 167, 164, 160, 157, 154, 150, 148, 145, 142, 139, 136, 133, 130,
    126, 123, 119, 117, 114, 111, 108, 105, 102,  99,  96,  92,  88,  87,  84,  81,
     78,  75,  72,  69,  67,  64,  60,  59,  56,  53,  51,  48,  46,  44,  41,  39,
     36,  35,  33,  31,  29,  27,  25,  23,  21,  20,  17,  16,  15,  14,  12,  11,
     10,   9,   8,   7,   5,   5,   4,   4,   3,   3,   2,   2,   1,   1,   0,   1,
      1,   1,   1,   2,   2,   2,   3,   3,   3,   5,   5,   6,   7,   8,   9,  10,
     12,  13,  13,  16,  17,  19,  20,  22,  24,  26,  28,  30,  31,  34,  36,  38,
     40,  42,  45,  47,  50,  52,  54,  57,  60,  62,  65,  68,  71,  74,  76,  79,
     81,  85,  88,  91,  94,  97, 100, 103, 106, 109, 111, 116, 119, 122, 125, 128,
};

/// COLOR.INC: its cosine, about 127 + 127·cos(2πi/256).
constexpr std::array <std::uint8_t, 256> cosine_table{
    254, 254, 254, 254, 253, 253, 253, 252, 252, 251, 250, 249, 248, 248, 247, 245,
    244, 243, 242, 240, 239, 237, 236, 234, 232, 231, 229, 227, 225, 223, 221, 219,
    217, 214, 212, 210, 207, 205, 202, 200, 197, 195, 192, 189, 186, 184, 181, 178,
    175, 172, 169, 166, 163, 160, 157, 154, 151, 148, 145, 142, 139, 136, 132, 129,
    126, 123, 120, 117, 114, 111, 108, 104, 101,  98,  95,  92,  89,  86,  83,  80,
     77,  75,  72,  69,  66,  64,  61,  58,  56,  53,  50,  48,  46,  43,  41,  39,
     36,  34,  32,  30,  28,  26,  24,  22,  21,  19,  17,  16,  14,  13,  12,  10,
      9,   8,   7,   6,   5,   4,   3,   3,   2,   2,   1,   1,   0,   0,   0,   0,
      0,   0,   0,   0,   1,   1,   2,   2,   3,   3,   4,   5,   6,   7,   8,   9,
     10,  12,  13,  14,  16,  17,  19,  21,  22,  24,  26,  28,  30,  32,  34,  36,
     39,  41,  43,  46,  48,  50,  53,  56,  58,  61,  63,  66,  69,  72,  75,  77,
     80,  83,  86,  89,  92,  95,  98, 101, 104, 108, 111, 114, 117, 120, 123, 126,
    129, 132, 136, 139, 142, 145, 148, 151, 154, 157, 160, 163, 166, 169, 172, 175,
    178, 181, 184, 186, 189, 192, 195, 197, 200, 202, 205, 207, 210, 212, 214, 217,
    219, 221, 223, 225, 227, 229, 231, 232, 234, 236, 237, 239, 240, 242, 243, 244,
    245, 247, 248, 248, 249, 250, 251, 252, 252, 253, 253, 253, 254, 254, 254, 254,
};

/// The program's counters, bytes it never sets before counting with them.
struct counters {
    std::uint8_t j = 0;
    std::uint8_t j2 = 0;
    std::uint8_t j3 = 0;
    std::uint8_t j4 = 0;
    std::uint8_t j5 = 0;
};

/**
 * @brief A plasma in text mode: every character an upper half block, its foreground one row of
 *        the plasma and its background the next.
 *
 * The program sets 80x50 text mode with the 8x8 font and fills the screen with the upper half
 * block, 223, in attribute 0. Each pass steps its counters j, j4 and j5 up and j2 and j3 down,
 * waits for two retraces, then works out rows 0 to 95 of the plasma: for row y it takes
 * a = S[y + j], b = C[y + j2], c = C[y + j3], d = S[y + j4] and e = C[y + j5] from its sine S
 * and cosine C, and for column x the byte S[x + a] + C[y + b] + C[x + y + c] + C[x + y + d] +
 * S[x + y + e], each index a byte, its top 3 bits a colour. An even row's colour is the
 * foreground, the block's top half, of the cell on text row y / 2 + 1, an odd row's the
 * background below it, so text rows 1 to 48 show the plasma in 80x96 dots, where the characters
 * alone would give 80x48. Colours 0 to 7 go through the BIOS's attribute palette to DAC entries
 * 0 to 5, 20 and 7; the program sets 1 to 5, 20 and 7 to dark greys and purples, and 0 stays the
 * BIOS's black.
 *
 * Port notes: ADVISORY by Daniel Vollmer (FuSi0N), after KRASh's concept. It wrote two lines
 * advertising a BBS on rows 0 and 49 through DOS, which writes the characters alone, so they
 * kept attribute 0, black on black, as did the cursor left after them; here those rows keep the
 * blocks they had, as black. It first stepped up every character but the spaces of the screen
 * it found, a retrace each, 255 times; here it starts with the plasma, its counters, which it
 * never set, at 0.
 */
class half_block_plasma final : public text_screen_effect {
public:
    half_block_plasma();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c = (S[x + a] + C[y + b] + C[x + y + c] + C[x + y + d] + S[x + y + e]) mod 256 / 32; "
               "a..e = S[y + j], C[y + j2], C[y + j3], S[y + j4], C[y + j5]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "ADVISORY: a plasma in 80x50 text mode, each character an upper half block whose two colours "
               "are two of its 96 rows (End: its hidden starfield).";
    }

    /// Whether a pass has seen End: the program goes on to its starfield.
    [[nodiscard]] bool to_starfield() const noexcept { return m_to_starfield; }
    /// The counters as the last pass left them.
    [[nodiscard]] const counters& count() const noexcept { return m_count; }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // One pass's rows of the plasma.
    void draw();

    counters m_count;
    bool m_second_retrace = false;          // the pass's first retrace has come
    bool m_end = false;                     // End pressed, no pass has seen it yet
    bool m_to_starfield = false;
};

half_block_plasma::half_block_plasma()
    : text_screen_effect(text_mode::vga_80x50) {
    text_mode_canvas& s = screen();
    // DAC entries 1 to 20 from the program's table, the ones it leaves empty black
    constexpr std::array <dac_color, 20> table{{{1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}, {9, 4, 7}, {0, 0, 0},
                                                {19, 0, 10}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
                                                {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
                                                {0, 0, 0}, {13, 3, 8}}};
    for (std::size_t i = 0; i < table.size(); ++i) {
        s.set_palette_color(static_cast <int>(i) + 1, table[i]);
    }
    s.clear(text_cell{223, 0x00});
    s.set_cursor_location(49 * text_mode_canvas::columns + 79);   // where its lines of text left it
}

void half_block_plasma::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::end)) {
        m_end = true;
    }
}

void half_block_plasma::frame() {
    m_second_retrace = !m_second_retrace;
    if (!m_second_retrace) {
        return;
    }
    ++m_count.j;
    --m_count.j2;
    --m_count.j3;
    ++m_count.j4;
    ++m_count.j5;
    draw();
    m_to_starfield = m_to_starfield || m_end;
}

void half_block_plasma::draw() {
    const auto colour = [](int x, int y, const std::array <std::uint8_t, 5>& t) {
        const auto at = [](const std::array <std::uint8_t, 256>& table, int i) {
            return table[static_cast <std::size_t>(i & 0xff)];
        };
        return static_cast <std::uint8_t>(((at(sine_table, x + t[0]) + at(cosine_table, y + t[1]) +
                                            at(cosine_table, x + y + t[2]) + at(cosine_table, x + y + t[3]) +
                                            at(sine_table, x + y + t[4])) & 0xff) >> 5);
    };
    const auto terms = [this](int y) {
        const auto at = [y](const std::array <std::uint8_t, 256>& table, std::uint8_t k) {
            return table[static_cast <std::size_t>((y + k) & 0xff)];
        };
        return std::array <std::uint8_t, 5>{at(sine_table, m_count.j), at(cosine_table, m_count.j2),
                                            at(cosine_table, m_count.j3), at(sine_table, m_count.j4),
                                            at(cosine_table, m_count.j5)};
    };
    for (int text_row = 1; text_row <= 48; ++text_row) {
        const auto row = screen().row(text_row);
        const int top = 2 * (text_row - 1);
        const auto top_terms = terms(top);
        const auto bottom_terms = terms(top + 1);
        for (int x = 0; x < text_mode_canvas::columns; ++x) {
            row[static_cast <std::size_t>(x)].attribute =
                static_cast <std::uint8_t>(colour(x, top, top_terms) | colour(x, top + 1, bottom_terms) << 4);
        }
    }
}

constexpr int star_count = 2048;
constexpr int field_size = 4096;            // Groesse: a star stays while its x and y are -2048 to 2047
constexpr int field_depth = 1024;           // Tiefe: and while its z is 1 to 1023

/// The steps of a table: entry i is table[i] - table[i - 1], a byte, and entry 0 @p first.
std::array <std::uint8_t, 256> steps_of(const std::array <std::uint8_t, 256>& table, std::uint8_t first) {
    std::array <std::uint8_t, 256> steps{};
    steps[0] = first;
    for (std::size_t i = 1; i < steps.size(); ++i) {
        steps[i] = static_cast <std::uint8_t>(table[i] - table[i - 1]);
    }
    return steps;
}

/**
 * @brief A starfield steered by sine tables: 2048 stars in mode 13h, flying at speeds that the
 *        steps of a sine and a cosine set anew each retrace.
 *
 * The stars start at random x and y from -2048 and z from 1. Each retrace the program clears
 * each star's last pixel, moves it back by the speeds, and gives it a new place if it left the
 * field or came to z = 0; otherwise it puts it at (160 + 16x / z, 100 + 16y / z), the quotients
 * rounded toward 0, in colour z / 16, unless that is off the screen, when it gives it a new
 * place too. Entries 1 to 63 of the palette are greys from white down, so the near stars are the
 * bright ones. Then j goes up, and every 8th time j4 up and j2 and j3 down, and the speeds
 * become: towards the viewer the byte S'[j] + C'[j4], up eight times the byte
 * S'[j2 + j3] + C'[j], and to the side eight times C'[u + S'[j3] - j], u the low byte of the
 * speed up, from S' and C', the steps of its sine and cosine, as its code adds them up. The
 * counters go on from where the plasma left them.
 *
 * Port notes: the hidden part of ADVISORY, on End. The program's generator gives numbers from 0
 * to its range itself, which it gives when its seeds mix to 0xffff, so x and y reach 2048 and z
 * 1025. The stars' last pixels start at the screen's first.
 */
class sine_steered_starfield final : public screen_effect {
public:
    explicit sine_steered_starfield(const counters& count);

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) on screen = (160, 100) + 16·(x, y) / z, colour z / 16; v_z = S'[j] + C'[j4], "
               "v_y = 8·(S'[j2 + j3] + C'[j])";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "ADVISORY's hidden part, on End: 2048 stars flying at speeds the steps of its sine and cosine "
               "steer.";
    }

private:
    void frame() override;

    // Random: the program's generator, three seeds mixed, times @p range, over 0xffff: 0 to range.
    std::uint16_t random(std::uint16_t range) noexcept;
    // NewStar: star @p i at a random place.
    void new_star(std::size_t i) noexcept;

    std::array <std::uint8_t, 256> m_sine_steps = steps_of(sine_table, 3);
    std::array <std::uint8_t, 256> m_cosine_steps = steps_of(cosine_table, 0);
    // The stars, 1 to 2048 as the program counts them
    std::array <std::uint16_t, star_count + 1> m_star_x{};
    std::array <std::uint16_t, star_count + 1> m_star_y{};
    std::array <std::uint16_t, star_count + 1> m_star_z{};
    std::array <std::uint16_t, star_count + 1> m_last_pixel{};    // each star's last pixel
    std::uint16_t m_seed = 0x348b;
    std::uint16_t m_seed2 = 0x7f34;
    std::uint16_t m_seed3 = 0x32bf;
    std::uint16_t m_speed_x = 0;
    std::uint16_t m_speed_y = 0;
    std::uint16_t m_speed_z = 0;
    counters m_count;
};

sine_steered_starfield::sine_steered_starfield(const counters& count)
    : screen_effect(mode_13h),
      m_count(count) {
    for (int i = 1; i <= 63; ++i) {
        screen().set_palette_color(i, dac_color(64 - i, 64 - i, 64 - i));
    }
    for (std::size_t i = star_count; i >= 1; --i) {
        new_star(i);
    }
}

std::uint16_t sine_steered_starfield::random(std::uint16_t range) noexcept {
    const auto rotate_left_2 = [](std::uint16_t v) { return static_cast <std::uint16_t>(v << 2 | v >> 14); };
    const auto rotate_right_1 = [](std::uint16_t v) { return static_cast <std::uint16_t>(v >> 1 | v << 15); };
    m_seed = rotate_left_2(static_cast <std::uint16_t>(m_seed + 0xa137));
    m_seed2 = rotate_right_1(static_cast <std::uint16_t>(m_seed2 + 0x63f7 + m_seed));
    m_seed3 = static_cast <std::uint16_t>(m_seed3 + 0x784a - m_seed2);
    const auto mixed = static_cast <std::uint16_t>((m_seed ^ m_seed3) + m_seed2);
    // Its product over 0xffff; a product too large to divide, never one of its ranges, is kept
    const std::uint32_t product = static_cast <std::uint32_t>(mixed) * range;
    return static_cast <std::uint16_t>(product >> 16 >= 0xffff ? product : product / 0xffff);
}

void sine_steered_starfield::new_star(std::size_t i) noexcept {
    m_star_x[i] = static_cast <std::uint16_t>(random(field_size) - field_size / 2);
    m_star_y[i] = static_cast <std::uint16_t>(random(field_size) - field_size / 2);
    m_star_z[i] = static_cast <std::uint16_t>(random(field_depth) + 1);
}

void sine_steered_starfield::frame() {
    const auto pixels = screen().pixels();
    // The quotient of a signed 16-bit times 16 by z, rounded toward 0, plus @p centre
    const auto project = [](std::uint16_t v, std::uint16_t z, int centre) {
        return static_cast <std::uint16_t>(static_cast <std::int16_t>(v << 4) / static_cast <int>(z) + centre);
    };
    for (std::size_t i = star_count; i >= 1; --i) {
        pixels[m_last_pixel[i]] = 0;
        m_star_z[i] = static_cast <std::uint16_t>(m_star_z[i] - m_speed_z);
        m_star_y[i] = static_cast <std::uint16_t>(m_star_y[i] - m_speed_y);
        m_star_x[i] = static_cast <std::uint16_t>(m_star_x[i] - m_speed_x);
        if (m_star_z[i] >= field_depth || m_star_z[i] == 0 ||
            static_cast <std::uint16_t>(m_star_y[i] + field_size / 2) >= field_size ||
            static_cast <std::uint16_t>(m_star_x[i] + field_size / 2) >= field_size) {
            new_star(i);
            continue;
        }
        const std::uint16_t y = project(m_star_y[i], m_star_z[i], screen_height / 2);
        if (y >= screen_height) {
            new_star(i);
            continue;
        }
        const std::uint16_t x = project(m_star_x[i], m_star_z[i], screen_width / 2);
        if (x >= screen_width) {
            new_star(i);
            continue;
        }
        m_last_pixel[i] = static_cast <std::uint16_t>(y * screen_width + x);
        pixels[m_last_pixel[i]] = static_cast <std::uint8_t>(m_star_z[i] >> 4);
    }
    ++m_count.j;
    if (m_count.j % 8 == 0) {
        ++m_count.j4;
        --m_count.j2;
        --m_count.j3;
    }
    // A byte as the program's cbw widens it, signed
    const auto widen = [](std::uint8_t b) { return static_cast <std::uint16_t>(static_cast <std::int8_t>(b)); };
    m_speed_z = widen(static_cast <std::uint8_t>(m_sine_steps[m_count.j] + m_cosine_steps[m_count.j4]));
    const auto up = static_cast <std::uint8_t>(m_sine_steps[static_cast <std::uint8_t>(m_count.j3 + m_count.j2)] +
                                              m_cosine_steps[m_count.j]);
    m_speed_y = static_cast <std::uint16_t>(widen(up) << 3);
    // The side's index goes on from the low byte of the speed up, as the program's AL does
    const auto side = static_cast <std::uint8_t>(static_cast <std::uint8_t>(m_speed_y) + m_sine_steps[m_count.j3] -
                                                m_count.j);
    m_speed_x = static_cast <std::uint16_t>(widen(m_cosine_steps[side]) << 3);
}

/**
 * @brief A text-mode plasma and, on End, a hidden starfield, the counters going on from the one
 *        to the other.
 *
 * Port notes: ADVISORY by Daniel Vollmer. Enter ends the program, in the plasma or the
 * starfield, and it starts again from the plasma; the details of its BBS it wrote as it ended
 * are not shown.
 */
class text_mode_plasma final : public effect_base {
public:
    text_mode_plasma() { start(); }

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();

    std::unique_ptr <half_block_plasma> m_plasma;
    std::unique_ptr <sine_steered_starfield> m_starfield;
};

void text_mode_plasma::start() {
    m_starfield.reset();
    m_plasma = std::make_unique <half_block_plasma>();
}

void text_mode_plasma::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
    if (m_starfield) {
        m_starfield->update(dt, in);
        return;
    }
    m_plasma->update(dt, in);
    if (m_plasma->to_starfield()) {
        m_starfield = std::make_unique <sine_steered_starfield>(m_plasma->count());
        m_plasma.reset();
    }
}

void text_mode_plasma::render(const neutrino::rect& viewport) {
    if (m_starfield) {
        m_starfield->render(viewport);
    } else {
        m_plasma->render(viewport);
    }
}

std::string_view text_mode_plasma::math_formula() const noexcept {
    return m_starfield ? m_starfield->math_formula() : m_plasma->math_formula();
}

std::string_view text_mode_plasma::description() const noexcept {
    return m_starfield ? m_starfield->description() : m_plasma->description();
}

} // namespace

std::unique_ptr <effect_base> make_text_mode_plasma() {
    return std::make_unique <text_mode_plasma>();
}

} // namespace demoscene
