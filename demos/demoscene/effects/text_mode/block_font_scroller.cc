#include "scrollers.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/cp437.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace demoscene {

namespace {

constexpr std::string_view oldy_text =
    "   brain made productions proudly presents...   caller maintenance v1.3...   hi to the beta and "
    "supportteam, sven van heel, mischa van schaijk and other people who know me...   now, press a key to "
    "enter the world of users...    ";

/**
 * @brief A text-mode scroller in a C64-style proportional font drawn with block characters, three
 *        rows tall.
 *
 * The font is three strings of CP437 block characters, each character a run of their columns with
 * a start and a width of its own; lower case shows as upper case, and a character the font lacks
 * is passed over. Each retrace rows 10 to 12 move two cells to the left and the character's next
 * font column is written into both new cells, so every font column is two cells wide; SCROLL2
 * moves one cell a retrace and writes one.
 *
 * Port notes: SCROLL ("Oldy") by Bas van Gaalen (1994), and SCROLL2, "the same as scroll.pas, but
 * smaller"; T steps between the two, and R starts it again.
 */
class block_font_scroller final : public text_screen_effect {
public:
    block_font_scroller();

    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    void start();
    void frame() override;
    void keys(const neutrino::input_snapshot& in) override;

    scroll_text m_text{oldy_text};
    std::array <std::string, 3> m_font;     // the font's three lines, CP437
    int m_char = 0;                         // where the character coming in starts, from 1
    int m_step = 0;                         // its columns done
    int m_steps = 0;                        // its width
    bool m_scroll2 = false;                 // SCROLL2's one cell a retrace
};

// SCROLL's font: three lines of block characters, each character some columns of them.
constexpr std::string_view oldy_upper =
        "   ▄███▄ ████▄ ▄████ ████▄ █████ █████ ▄███▄ ██ █"
        "█ ██ █████ ██ ██ ██    ██▄ ▄██ ████▄ ▄███▄ ████▄ "
        "▄███▄ ████▄ ▄████ ████▄ ██ ██ ██ ██ ██   ██ ██ ██"
        " ██ ██ █████ ▄███▄ ███  ████▄ ████▄ ██ ██ █████ ▄"
        "████ █████ ▄███▄ ▄███▄        ▄█▀ ▄█▀▄█▀ ██ ▄███▄";
constexpr std::string_view oldy_middle =
        "   ██▄██ ██▄█▀ ██    ██ ██ ██▄▄  ██▄▄  ██ ▄▄ ██▄█"
        "█ ██    ██ ██▄█▀ ██    ██▀█▀██ ██ ██ ██ ██ ██▄█▀ "
        "██ ██ ██▄█▀ ▀█▄▄     ██ ██ ██ ██ ██ ██▄█▄██ ▀█▄█▀"
        " ▀█▄██  ▄▄█▀ ██ ██  ██   ▄▄█▀  ▄▄█▀ ██▄██ ██▄▄  █"
        "█▄▄     ██ ▀█▄█▀ ▀█▄██                   ██  ▄▄█▀";
constexpr std::string_view oldy_lower =
        "   ██ ██ ██▄██ ▀█▄▄▄ ██▄█▀ ██▄▄▄ ██    ▀█▄█▀ ██ █"
        "█ ██ ▄▄▄█▀ ██ ██ ██▄▄▄ ██   ██ ██ ██ ▀█▄█▀ ██    "
        "▀█▄██ ██ ██ ▄▄▄█▀    ██ ▀█▄█▀  ▀█▀  ██▀ ▀██ ██ ██"
        " ▄▄▄█▀ ██▄▄▄ ▀█▄█▀ ▄██▄ ██▄▄▄ ▄▄▄█▀    ██ ▄▄▄█▀ ▀"
        "█▄█▀    ██ ▀█▄█▀ ▄▄▄█▀ ██ ▄█▀            ▄▄  ▄▄  ";

// Where each of ASCII 32 (' ') to 90 ('Z') starts in SCROLL's font lines, counted from 1 (0:
// the font has no such character), and its width.
constexpr std::array <int, 59> oldy_start = {
    1, 238, 231, 0, 0, 0, 0, 227, 0, 0, 0, 0, 223, 0, 220, 0, 161, 167, 172, 178,
    184, 190, 196, 202, 208, 214, 0, 0, 0, 0, 0, 241, 0, 4, 10, 16, 22, 28, 34, 40,
    46, 52, 55, 61, 67, 73, 81, 87, 93, 99, 105, 111, 117, 123, 129, 135, 143, 149, 155,
};
constexpr std::array <int, 59> oldy_width = {
    3, 3, 7, 0, 0, 0, 0, 4, 0, 0, 0, 0, 4, 0, 3, 0, 6, 5, 6, 6,
    6, 6, 6, 6, 6, 6, 0, 0, 0, 0, 0, 6, 0, 6, 6, 6, 6, 6, 6, 6,
    6, 3, 6, 6, 6, 8, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 6, 6, 6,
};

block_font_scroller::block_font_scroller()
    : text_screen_effect(text_mode::vga_80x25),
      m_font{to_cp437(oldy_upper), to_cp437(oldy_middle), to_cp437(oldy_lower)} {
    start();
}

void block_font_scroller::start() {
    text_mode_canvas& screen = new_screen();
    m_text.restart();
    m_char = 0;
    m_step = 0;
    m_steps = 0;
    screen.set_cursor_visible(false);
    for (int row = 9; row <= 13; ++row) {
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            screen.cell(column, row) = text_cell{' ', 0x00};
        }
    }
}

void block_font_scroller::frame() {
    if (m_step == m_steps) {
        // Lower case is the font's upper case; a character it lacks is passed over.
        int start = 0;
        int width = 0;
        while (width == 0) {
            unsigned char c = m_text.next();
            if (c > 'Z') {
                c = static_cast <unsigned char>(c - 32);
            }
            if (c >= ' ' && c <= 'Z') {
                start = oldy_start[static_cast <std::size_t>(c - ' ')];
                width = oldy_width[static_cast <std::size_t>(c - ' ')];
            }
        }
        m_char = start;
        m_step = 0;
        m_steps = width;
    }
    // Two cells a retrace, the font column written into both: each is two cells wide; SCROLL2's
    // one, into the last.
    const int cells = m_scroll2 ? 1 : 2;
    for (int line = 0; line < 3; ++line) {
        scroll_left(screen().row(10 + line), static_cast <std::size_t>(cells));
        const char c = m_font[static_cast <std::size_t>(line)][static_cast <std::size_t>(m_char - 1 + m_step)];
        const text_cell cell{static_cast <std::uint8_t>(c), 0x0B};
        for (int column = text_mode_canvas::columns - cells; column < text_mode_canvas::columns; ++column) {
            screen().cell(column, 10 + line) = cell;
        }
    }
    ++m_step;
}

void block_font_scroller::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
    if (in.pressed(neutrino::key::t)) {
        m_scroll2 = !m_scroll2;
        start();
    }
}

std::string_view block_font_scroller::math_formula() const noexcept {
    return "cells(80 - n..79, r) = line[r][start(c) + i]; shift n cells a retrace, n = 2 (SCROLL), 1 (SCROLL2)";
}

std::string_view block_font_scroller::description() const noexcept {
    return m_scroll2 ? "SCROLL2: a C64-style proportional font drawn with block characters, three rows tall, a "
                       "cell a retrace."
                     : "SCROLL: a C64-style proportional font drawn with block characters, three rows tall, each "
                       "font column two cells wide, two cells a retrace.";
}

} // namespace

std::unique_ptr <effect_base> make_block_font_scroller() {
    return std::make_unique <block_font_scroller>();
}

} // namespace demoscene
