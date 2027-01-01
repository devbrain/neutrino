#include "palette_fades.hh"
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
 * @brief A cross-fade in three palette entries: each line of text fades in as the one before
 *        fades out, no pixel redrawn while they do.
 *
 * The lines are drawn at the middle of the screen in the 8x8 ROM font, in entries 1 and 2 by
 * turns; a pixel already lit by the line before takes the sum of the two, entry 3, which stays
 * green. Over 64 retraces the new line's entry rises to green, (i/2, i, i/2), and the old one's
 * falls to black, so one line melts into the next. After a second or two the faded line's
 * pixels are cleared, the shown line's all take its entry, and the next line is drawn in the
 * other.
 *
 * Port notes: XFADE by Bas van Gaalen. Enter, a key, ends a wait early.
 */
class cross_fade final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "new: (i/2, i, i/2), old: ((63 - i)/2, 63 - i, (63 - i)/2), i = 0..63; both lit: 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "XFADE: Bas's credits, each line cross-faded into the next through three DAC entries.";
    }

private:
    retrace_task run() override;
    void clear_text(std::uint8_t color, std::uint8_t new_color);
    void write_text(std::uint8_t color, std::uint8_t current, std::string_view text);

    static constexpr std::array <std::string_view, 13> credits{
        "This cross-fade", "routine was made by", "Bas van Gaalen", "Code and idea", "inspired by",
        "David Proper", "This routine was", "enhanced a bit", "in comparison with", "David's one...",
        "cu later", "alligator!", ""};

    rom_glyphs m_font = rom_glyphs::of(neutrino::bios_font::cga_8x8);  // getfont(font8x8)
};

void cross_fade::clear_text(std::uint8_t color, std::uint8_t new_color) {
    const auto pixels = screen().pixels();
    for (int x = 0; x < screen_width; ++x) {
        for (int y = 100; y <= 107; ++y) {
            std::uint8_t& pixel = pixels[static_cast <std::size_t>(y * screen_width + x)];
            if (pixel == color) {
                pixel = 0;
            } else if (pixel != 0) {
                pixel = new_color;
            }
        }
    }
}

void cross_fade::write_text(std::uint8_t color, std::uint8_t current, std::string_view text) {
    const auto pixels = screen().pixels();
    const int x = centred(screen_width, 8 * static_cast <int>(text.size()));
    for_each_text_pixel(m_font, text, {x + 8, 100}, [&](int px, int py) {
        std::uint8_t& pixel = pixels[static_cast <std::size_t>(py * screen_width + px)];
        pixel = pixel == current ? static_cast <std::uint8_t>(color + current) : color;
    });
}

retrace_task cross_fade::run() {
    set_mode_13h();
    screen().set_palette_color(1, dac_color(0, 0, 0));
    screen().set_palette_color(2, dac_color(0, 0, 0));
    screen().set_palette_color(3, dac_color(63 / 2, 63, 63 / 2));
    std::uint8_t color = 1;
    std::size_t line = 0;
    for (;;) {
        const auto other = static_cast <std::uint8_t>(3 - color);
        clear_text(color, other);
        write_text(color, other, credits[line]);
        for (int i = 0; i < 64; ++i) {
            co_await wait_retrace();
            screen().set_palette_color(color, dac_color(i / 2, i, i / 2));
            screen().set_palette_color(other, dac_color((63 - i) / 2, 63 - i, (63 - i) / 2));
        }
        co_await wait_key(1);
        color = static_cast <std::uint8_t>(color % 2 + 1);
        line = (line + 1) % credits.size();
    }
}

} // namespace

std::unique_ptr <effect_base> make_cross_fade() {
    return std::make_unique <cross_fade>();
}

} // namespace demoscene
