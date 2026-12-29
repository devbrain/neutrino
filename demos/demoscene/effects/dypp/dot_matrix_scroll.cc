#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/scroll_text.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief SCR_SIN by Bas van Gaalen: the scroll of the second part of Future Crew's Unreal, as
 *        Bas saw it: a text in the 8x8 font scrolled as a matrix of loose dots, two pixels
 *        apart, each dot raised by a sine along its column and slanted by another along its row,
 *        coloured in rainbow stripes that move with the text.
 *
 * Each dot is erased where it was and drawn where it now is, straight on the screen after the
 * retrace. The program counts its sine's index down from 0 in a word: each time it passes 0 it
 * goes to 65535, whose remainder by 255 is 0, not 254, so the scroll pauses there a column, and
 * that word plus a column's, a word too, wraps to the column's less one. A dot's
 * stripe, the character's index plus its row less its column, is a word too: where it would be
 * below 0 it wraps to 65535 and down, whose remainders by 60 go on from 15, not from 59.
 */
class dot_matrix_scroll final : public bas_program {
public:
    dot_matrix_scroll();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(x, y) = (2x + s(x + y) - 140, 2y + s(t + x + 3y)), s(i) = 140 + round(40·sin(4πi / 255))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "SCR_SIN: a scroll of loose dots on two sines, after the scroll of Future Crew's Unreal.";
    }

private:
    static constexpr int sine_offset = 140;
    static constexpr int sine_amplitude = 40;
    static constexpr int sine_length = 255;
    static constexpr int spacing = 2;
    static constexpr int curve = 3;
    static constexpr int column_count = 279 / spacing + 1;
    static constexpr int row_count = 8;
    static constexpr int scroll_speed = -1;
    static constexpr std::string_view text =
        " Hai world... This looks a bit like the scroll of the second part"
        " of Future Crew's Unreal demo (part one)...     It's not filled"
        " but it sure looks nicer (imho)...                               ";

    retrace_task run() override;

    std::array <std::uint16_t, sine_length> m_sine{};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);  // getfont(font8x8)
    // the dots column by column, as the Pascal arrays [0..xmax, 0..ymax] hold them: column x's
    // at x·row_count to x·row_count + row_count - 1
    std::array <std::uint8_t, column_count * row_count> m_bitmap{};
    std::array <std::uint16_t, column_count * row_count> m_drawn_at{};
};

dot_matrix_scroll::dot_matrix_scroll() {
    for (int i = 0; i < sine_length; ++i) {
        const double v = std::sin(i * 4 * std::numbers::pi / sine_length) * sine_amplitude;
        m_sine[static_cast <std::size_t>(i)] = static_cast <std::uint16_t>(std::lround(v) + sine_offset);
    }
}

retrace_task dot_matrix_scroll::run() {
    set_mode_13h();
    m_bitmap.fill(0);
    m_drawn_at.fill(0);
    static_assert(text.size() < 256, "Bas's index into the text is a byte");
    scroll_text scroll(text);
    std::uint16_t phase = 0;
    const auto pixels = screen().pixels();
    do {
        const unsigned char c = scroll.next();
        // Bas's index into the text, counted from 1, has moved on to the next character: the dots'
        // stripes are worked out from it
        const auto text_pos = static_cast <std::uint8_t>(scroll.position() + 1);
        for (int i = 0; i < 8; ++i) {
            // every column but the last one to the left
            std::memmove(m_bitmap.data(), m_bitmap.data() + row_count, row_count * (column_count - 1));
            for (int y = 0; y < row_count; ++y) {
                const bool lit = m_font.lit(c, y, i);
                // text_pos + y - i, a byte's sum less a word, is a word in Turbo Pascal
                const auto stripe = static_cast <std::uint16_t>(text_pos + y - i);
                m_bitmap[(column_count - 1) * row_count + static_cast <std::size_t>(y)] =
                    lit ? static_cast <std::uint8_t>(stripe % 60 + 32) : std::uint8_t{0};
            }
            co_await wait_retrace();
            for (int x = 0; x < column_count; ++x) {
                for (int y = 0; y < row_count; ++y) {
                    const auto dot = static_cast <std::size_t>(x * row_count + y);
                    std::uint16_t& at = m_drawn_at[dot];
                    pixels[at] = 0;
                    // phase + x, two words, wraps at 16 bits before the integer curve·y joins it
                    const int angle = static_cast <std::uint16_t>(phase + x) + curve * y;
                    const std::uint16_t rise = m_sine[static_cast <std::size_t>(angle % sine_length)];
                    const std::uint16_t slant = m_sine[static_cast <std::size_t>((x + y) % sine_length)];
                    at = static_cast <std::uint16_t>((spacing * y + rise) * 320 + spacing * x + slant - sine_offset);
                    pixels[at] = m_bitmap[dot];
                }
            }
            // a word less one: from 0 the Pascal sum is -1, stored as 65535
            phase = static_cast <std::uint16_t>((phase + scroll_speed) % sine_length);
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_dot_matrix_scroll() {
    return std::make_unique <dot_matrix_scroll>();
}

} // namespace demoscene
