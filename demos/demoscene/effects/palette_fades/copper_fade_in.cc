#include "palette_fades.hh"
#include "../../raster/scroll.hh"
#include "../../screen/screen_effect.hh"
#include "../../text/text_mode_canvas.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A copper fade-in: one palette entry rewritten at every text row, from a table that
 *        brightens as it runs down, fades the lines of text in row by row.
 *
 * All the text is in colour 1, and DAC entry 1 is rewritten every 16 scanlines of the 80x25
 * text mode, at each text row, from a table of 20 colours, 60 bytes. Each retrace the table's
 * first byte rises by one, up to 63, and every byte moves one place on, so the brightness runs
 * down the table a byte a retrace: each band rises from black to white three retraces behind
 * the one above it, and the lines light one after another from the top.
 *
 * Port notes: COPPER7 by Bas van Gaalen, his "bar-fade in, copper v7.0". As COPPER5 does, it
 * writes an entry's red and green before a band and its blue after it, so the colour changes in
 * the horizontal retrace after the band's 16th scanline: row r shows band r - 1, and the rows
 * past the 20th and the first show the last band's. Enter, a key, ends the program, which starts
 * again.
 */
class copper_fade_in final : public text_screen_effect {
public:
    copper_fade_in();
    copper_fade_in(const copper_fade_in&) = delete;      // the retrace hook holds this
    copper_fade_in& operator=(const copper_fade_in&) = delete;

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pal[0] += 1 (to 63), pal[i + 1] ← pal[i]; text row r: DAC 1 = pal[3(r - 1) .. 3(r - 1) + 2]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER7: DAC entry 1 rewritten a text row at a time, fading the lines of blue text in.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    static constexpr int bands = 20;                    // the bands, a text row each
    static constexpr int band_scanlines = 16;           // scanlines a band

    void start();
    void incbars();

    std::array <std::uint8_t, 3 * bands> m_band_colors{};
    dac_color m_first;                                  // DAC entry 1 as the frame's scan-out begins
};

copper_fade_in::copper_fade_in()
    : text_screen_effect(text_mode::vga_80x25) {
    start();
    screen().on_horizontal_retrace([this](text_mode_canvas& screen, int scanline) {
        if (scanline == 0) {
            screen.set_palette_color(1, m_first);
        } else if (scanline % band_scanlines == 0 && scanline <= band_scanlines * bands) {
            const auto band_at = static_cast <std::size_t>(3 * (scanline / band_scanlines - 1));
            screen.set_palette_color(1,
                                     dac_color(m_band_colors[band_at], m_band_colors[band_at + 1],
                                               m_band_colors[band_at + 2]));
        }
    });
}

void copper_fade_in::start() {
    // textmode(co80); the first copperbars, all black; the text in colour 1 on black
    screen().clear();
    screen().set_palette_color(1, dac_color(0, 0, 42));
    m_first = to_dac_color(screen().get_palette_color(1));
    m_band_colors.fill(0);
    screen().write(0, 1, "Is this what you mean?", 0x01);
    for (int i = 1; i <= 15; ++i) {
        screen().write(0, 2 + i, "Test line " + std::to_string(i), 0x01);
    }
    screen().set_cursor_location(18 * text_mode_canvas::columns);
}

void copper_fade_in::incbars() {
    if (m_band_colors[0] < 63) {
        ++m_band_colors[0];
    }
    scroll_right(m_band_colors, 1);
}

void copper_fade_in::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void copper_fade_in::frame() {
    m_first = dac_color(m_band_colors[3 * bands - 3], m_band_colors[3 * bands - 2], m_band_colors[3 * bands - 1]);
    incbars();
}

} // namespace

std::unique_ptr <effect_base> make_copper_fade_in() {
    return std::make_unique <copper_fade_in>();
}

} // namespace demoscene
