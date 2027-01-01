#include "stretchers.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../raster/scroll.hh"
#include "../../runtime/pascal_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A logo stretched row by row by a table of steps, each column bobbing by the same table.
 *
 * The 157x41 logo is drawn with its pixels doubled across. A pen starts at row 0, and each logo
 * row y moves it down by diffsin[(y + i + j) mod 64] and is drawn there, one row high, so the rows
 * spread apart where the steps are large; a row whose step is 0 is left out. Each pixel of column
 * x is drawn diffsin[(i + j + x) mod 64] rows lower. i goes up by 1 a frame and j down by 2, so the
 * stretch travels along the logo. Each row of memory shows on four scanlines, so the first 100 of
 * the 200 rows fill the display. A frame is drawn on a page of its own, copied to the screen after
 * the retrace and then cleared.
 *
 * Port notes: STRETCH by Bas van Gaalen, with the logo of EXPLORER.INC. Its indices are words, the
 * table's 64 entries taking their low bits.
 */
class explorer_stretch final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "row y at Σ diffsin[(y' + i + j) mod 64] for y' ≤ y, column x down by diffsin[(i + j + x) mod 64]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "STRETCH: the 157x41 Explorer logo stretched scanline by scanline by a differential sine.";
    }

private:
    static constexpr int width = 157;
    static constexpr int height = 41;
    static constexpr std::array <std::uint8_t, 64> offsets{
        0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 5, 5, 4, 4, 3, 3,
        4, 4, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 1, 1, 1, 2, 2, 2, 3,
        3, 3, 4, 4, 3, 3, 2, 2, 1, 1, 0, 0, 0, 1, 1, 2, 3, 4, 3, 2, 1, 1, 0, 0};

    retrace_task run() override;

    std::array <std::uint8_t, screen_pixel_count> m_page{};
};

retrace_task explorer_stretch::run() {
    set_mode_13h();
    screen().set_max_scan_line(3);
    const picture& logo = explorer_logo();
    set_palette(to_dac_colors(logo.palette));
    clear(m_page);
    std::uint16_t phase1 = 0;
    std::uint16_t phase2 = 40;
    do {
        stretch_rows(height, 0,
                     [&](int y) { return offsets[static_cast <std::size_t>((y + phase1 + phase2) & 0x3f)]; },
                     [&](int y, int pen, int) {
                         for (int x = 0; x < width; ++x) {
                             const std::uint8_t color = logo.pixels[static_cast <std::size_t>(y * width + x)];
                             const int bob = offsets[static_cast <std::size_t>((phase1 + phase2 + x) & 0x3f)];
                             const auto at = static_cast <std::size_t>((pen + bob) * screen_width + x + x);
                             m_page[at] = color;
                             m_page[at + 1] = color;
                         }
                     });
        co_await wait_retrace();
        flip(m_page, screen().pixels());
        clear(m_page);
        ++phase1;
        phase2 = static_cast <std::uint16_t>(phase2 - 2);
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_explorer_stretch() {
    return std::make_unique <explorer_stretch>();
}

} // namespace demoscene
