#include "dypps.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/rom_glyphs.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief DYCP by Bas van Gaalen: different Y character positions, the C64 classic. A line of
 *        text whose characters each ride their own point of a sine, 8 pixels apart, a step
 *        a retrace, each erased where it was the retrace before and drawn where it is now.
 *
 * The program draws the VGA BIOS's 8x8 font, which it reads where the BIOS of Bas's card kept
 * it; here it is the VGA's 8x8 font. It erases the characters where the step before put them
 * by its counter less one, which at the counter's wrap from 255 to 0 is not where they were:
 * that retrace leaves their old pictures behind, until a character passes over them.
 */
class dycp final : public bas_program {
public:
    dycp();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "yᵢ = 150 + round(25·sin(6π·((t + 2i) mod 255) / 255)), xᵢ = 40 + 8i";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "DYCP: each character of a line of text riding its own point of a sine.";
    }

private:
    static constexpr std::string_view text = "Howdy folks, this is a DYCP";

    retrace_task run() override;
    void write_char(char c, int x, int y, std::uint8_t color);
    void clear_char(int x, int y);

    std::array <std::uint8_t, 256> m_sine{};
    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);
};

dycp::dycp() {
    for (std::size_t i = 0; i < m_sine.size(); ++i) {
        const double v = std::sin(6 * static_cast <double>(i) * std::numbers::pi / 255) * 25;
        m_sine[i] = static_cast <std::uint8_t>(std::lround(v) + 150);
    }
}

void dycp::write_char(char c, int x, int y, std::uint8_t color) {
    const auto pixels = screen().pixels();
    for_each_text_pixel(m_font, std::string_view(&c, 1), {x, y}, [&](int px, int py) {
        pixels[static_cast <std::size_t>(py * 320 + px)] = color;
    });
}

void dycp::clear_char(int x, int y) {
    const auto pixels = screen().pixels();
    for (int j = 0; j < 8; ++j) {
        for (int k = 0; k < 8; ++k) {
            pixels[static_cast <std::size_t>((y + j) * 320 + x + k)] = 0;
        }
    }
}

retrace_task dycp::run() {
    set_mode_13h();
    std::uint8_t phase = 0;
    do {
        co_await wait_retrace();
        // the characters counted from 1: the first's column and phase are 1 on
        for (int i = 1; i <= static_cast <int>(text.size()); ++i) {
            clear_char(40 + i * 8, m_sine[static_cast <std::size_t>((phase - 1 + 2 * i) % 255)]);
        }
        for (int i = 1; i <= static_cast <int>(text.size()); ++i) {
            write_char(text[static_cast <std::size_t>(i - 1)], 40 + i * 8,
                       m_sine[static_cast <std::size_t>((phase + 2 * i) % 255)], 7);
        }
        ++phase;
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_dycp() {
    return std::make_unique <dycp>();
}

} // namespace demoscene
