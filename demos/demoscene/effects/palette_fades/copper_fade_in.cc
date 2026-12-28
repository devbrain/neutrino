#include "palette_fades.hh"
#include "../../retrace_clock.hh"
#include "../../text_mode_canvas.hh"

#include <neutrino/video/image/palette.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief COPPER7 by Bas van Gaalen, his "bar-fade in, copper v7.0": lines of blue text that copper
 *        bars fade in from black to white, row by row.
 *
 * The text is written in colour 1, and the program rewrites DAC entry 1 once every 16 scanlines
 * of the 80x25 text mode -- each text row -- from a table of 20 colours, 60 bytes. Each retrace
 * it raises the table's first byte by one, up to 63, and moves every byte one place on, so the
 * brightness runs down the table and through red, green and blue in turn. As COPPER5 does, it
 * writes an entry's red and green before a band and its blue after it, so the colour changes in
 * the horizontal retrace after the band's 16th scanline: row r shows band r - 1, the rows past
 * the 20th and the first the last band's. A key (Enter) ends the program, which starts again.
 */
class copper_fade_in final : public effect_base {
public:
    copper_fade_in();
    copper_fade_in(const copper_fade_in&) = delete;      // the retrace hook holds this
    copper_fade_in& operator=(const copper_fade_in&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pal[0] += 1 (to 63), pal[i + 1] ← pal[i]; text row r: DAC 1 = pal[3(r - 1) .. 3(r - 1) + 2]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "COPPER7: DAC entry 1 rewritten a text row at a time, fading the lines of blue text in.";
    }

private:
    static constexpr int size = 20;                     // the bands, a text row each
    static constexpr int band = 16;                     // scanlines a band

    void start();
    void incbars();

    std::array <std::uint8_t, 3 * size> m_pal{};
    std::array <std::uint8_t, 3> m_first{};             // DAC entry 1 as the frame's scan-out begins
    text_mode_canvas m_screen = text_mode_canvas::create(text_mode::vga_80x25);
    retrace_clock m_clock;
};

copper_fade_in::copper_fade_in() {
    start();
    m_screen.on_horizontal_retrace([this](text_mode_canvas& screen, int scanline) {
        if (scanline == 0) {
            screen.set_dac_color(1, neutrino::from_vga6(m_first[0], m_first[1], m_first[2]));
        } else if (scanline % band == 0 && scanline <= band * size) {
            const auto cc = static_cast <std::size_t>(3 * (scanline / band - 1));
            screen.set_dac_color(1, neutrino::from_vga6(m_pal[cc], m_pal[cc + 1], m_pal[cc + 2]));
        }
    });
}

void copper_fade_in::start() {
    // textmode(co80); the first copperbars, all black; the text in colour 1 on black
    m_screen.clear();
    m_screen.set_dac_color(1, neutrino::from_vga6(0, 0, 42));
    const neutrino::color first = m_screen.get_dac_color(1);
    m_first = {static_cast <std::uint8_t>(first.r >> 2), static_cast <std::uint8_t>(first.g >> 2),
               static_cast <std::uint8_t>(first.b >> 2)};
    m_pal.fill(0);
    m_screen.write(0, 1, "Is this what you mean?", 0x01);
    for (int i = 1; i <= 15; ++i) {
        m_screen.write(0, 2 + i, "Test line " + std::to_string(i), 0x01);
    }
    m_screen.set_cursor_location(18 * text_mode_canvas::columns);
}

void copper_fade_in::incbars() {
    if (m_pal[0] < 63) {
        ++m_pal[0];
    }
    for (int i = 3 * size - 2; i >= 0; --i) {
        m_pal[static_cast <std::size_t>(i) + 1] = m_pal[static_cast <std::size_t>(i)];
    }
}

void copper_fade_in::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
    for (int i = m_clock.advance(dt); i > 0; --i) {
        m_screen.vertical_retrace();
        m_first = {m_pal[3 * size - 3], m_pal[3 * size - 2], m_pal[3 * size - 1]};
        incbars();
    }
}

void copper_fade_in::render(const neutrino::rect& viewport) {
    m_screen.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_copper_fade_in() {
    return std::make_unique <copper_fade_in>();
}

} // namespace demoscene
