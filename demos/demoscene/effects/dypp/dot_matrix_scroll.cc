#include "dypps.hh"
#include "../../bas_program.hh"
#include "../../text_mode_canvas.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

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
    static constexpr int sofs = 140;
    static constexpr int samp = 40;
    static constexpr int slen = 255;
    static constexpr int size = 2;
    static constexpr int curve = 3;
    static constexpr int xmax = 279 / size;
    static constexpr int ymax = 7;
    static constexpr int scrspd = -1;
    static constexpr std::string_view scrtxt =
        " Hai world... This looks a bit like the scroll of the second part"
        " of Future Crew's Unreal demo (part one)...     It's not filled"
        " but it sure looks nicer (imho)...                               ";

    retrace_task run() override;

    std::array <std::uint16_t, slen + 1> m_stab{};
    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);  // getfont(font8x8)
    // the Pascal arrays [0..xmax, 0..ymax]: column x's dots at x·(ymax + 1) to x·(ymax + 1) + ymax
    std::array <std::uint8_t, (xmax + 1) * (ymax + 1)> m_bitmap{};
    std::array <std::uint16_t, (xmax + 1) * (ymax + 1)> m_postab{};
};

dot_matrix_scroll::dot_matrix_scroll() {
    for (int i = 0; i <= slen; ++i) {
        const double v = std::sin(i * 4 * std::numbers::pi / slen) * samp;
        m_stab[static_cast <std::size_t>(i)] = static_cast <std::uint16_t>(std::lround(v) + sofs);
    }
}

retrace_task dot_matrix_scroll::run() {
    setvideo();
    m_bitmap.fill(0);
    m_postab.fill(0);
    std::uint8_t scridx = 1;
    std::uint16_t sinidx = 0;
    const auto pixels = screen().pixels();
    do {
        const auto curchar = static_cast <std::size_t>(static_cast <unsigned char>(scrtxt[scridx - 1u]));
        scridx = static_cast <std::uint8_t>(1 + scridx % scrtxt.size());
        for (int i = 0; i <= 7; ++i) {
            // move(bitmap[1, 0], bitmap[0, 0], (ymax + 1)·xmax): a column to the left
            std::memmove(m_bitmap.data(), m_bitmap.data() + ymax + 1, (ymax + 1) * xmax);
            for (int y = 0; y <= ymax; ++y) {
                const bool lit = ((m_font[8 * curchar + static_cast <std::size_t>(y)] << i) & 0x80) != 0;
                // scridx + y - i, a byte's sum less a word, is a word in Turbo Pascal
                const auto stripe = static_cast <std::uint16_t>(scridx + y - i);
                m_bitmap[xmax * (ymax + 1) + static_cast <std::size_t>(y)] =
                    lit ? static_cast <std::uint8_t>(stripe % 60 + 32) : std::uint8_t{0};
            }
            co_await vretrace();
            for (int x = 0; x <= xmax; ++x) {
                for (int y = 0; y <= ymax; ++y) {
                    const auto dot = static_cast <std::size_t>(x * (ymax + 1) + y);
                    std::uint16_t& at = m_postab[dot];
                    pixels[at] = 0;
                    // sinidx + x, two words, wraps at 16 bits before the integer curve·y joins it
                    const int phase = static_cast <std::uint16_t>(sinidx + x) + curve * y;
                    const std::uint16_t rise = m_stab[static_cast <std::size_t>(phase % slen)];
                    const std::uint16_t slant = m_stab[static_cast <std::size_t>((x + y) % slen)];
                    at = static_cast <std::uint16_t>((size * y + rise) * 320 + size * x + slant - sofs);
                    pixels[at] = m_bitmap[dot];
                }
            }
            // a word less one: from 0 the Pascal sum is -1, stored as 65535
            sinidx = static_cast <std::uint16_t>((sinidx + scrspd) % slen);
        }
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_dot_matrix_scroll() {
    return std::make_unique <dot_matrix_scroll>();
}

} // namespace demoscene
