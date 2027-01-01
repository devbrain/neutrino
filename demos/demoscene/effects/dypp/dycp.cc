#include "dypps.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/pascal_program.hh"
#include "../../text/rom_glyphs.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A DYCP, different Y character positions: each character of a line of text at its own
 *        height on a sine.
 *
 * The 27 characters stand 8 pixels apart from x = 48, and character i's top is
 * sine[(phase + 2i) mod 255], the table three turns of 25 about 150 in 255 entries, so each
 * character is two steps along the wave from the one before. Each retrace every character's 8x8
 * box is cleared where it was drawn the retrace before, the character is drawn where it is now,
 * and the phase moves on a step: only the characters' boxes are ever touched.
 *
 * Port notes: DYCP.PAS by Bas van Gaalen. It read the 8x8 font where the BIOS of Bas's card kept
 * it; here it is the VGA's. It finds where a character was by its counter less one, which at the
 * counter's wrap from 255 to 0 is not where it was: that retrace leaves the old pictures behind,
 * until a character passes over them.
 */
class dycp final : public pascal_program {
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
    fill_sine_table(m_sine, {.amplitude = 25, .offset = 150, .turns = 3, .period = 255});
}

void dycp::write_char(char c, int x, int y, std::uint8_t color) {
    for_each_text_pixel(m_font, std::string_view(&c, 1), {x, y}, [this, color](int px, int py) {
        screen().draw_point(px, py, color);
    });
}

void dycp::clear_char(int x, int y) {
    const auto pixels = screen().pixels();
    for (int j = 0; j < 8; ++j) {
        for (int k = 0; k < 8; ++k) {
            pixels[static_cast <std::size_t>((y + j) * screen_width + x + k)] = 0;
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
