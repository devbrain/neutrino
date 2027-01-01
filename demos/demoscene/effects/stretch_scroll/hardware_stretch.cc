#include "stretchers.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../pictures/picture.hh"
#include "../../runtime/pascal_program.hh"
#include "../../screen/display.hh"
#include "../../screen/offset_list.hh"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A picture unrolled down the screen by the CRTC's offset register, a scanline further each
 *        retrace, then rolled up again.
 *
 * The offset is how far in memory a row starts from the row before, so an offset of 0 shows one
 * row down the rest of the screen. The picture is drawn with the offset at 0, all of it showing its
 * first row. After a second, each retrace sets the offset to 40 (a row of 320 pixels) in the
 * vertical retrace and back to 0 after i + 1 horizontal ones, i rising by 1 a retrace to 399: the
 * picture unrolls, the last row it reaches drawn down to the bottom. Then the offset stays 40 for a
 * second, and i falls back to 0, the picture rolling up; a second later the program ends.
 *
 * Port notes: STRETCH of GFXFX2 by Bas van Gaalen (1995), his "full screen hardware stretch",
 * showing GFXFX2.PCX, the picture it was shipped with, which it loaded from its command line. A
 * key ends the roll or the wait it comes in, and one that ends a roll ends the wait after it too.
 */
class hardware_stretch final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "offset(s) = 320 for scanlines s ≤ i, 0 after: row r shows memory row min(r, ⌊i/2⌋)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "STRETCH (1995): a picture unrolled down the screen and rolled up by the CRTC's offset, "
               "a scanline further each retrace.";
    }

private:
    static constexpr int scanlines = 400;
    static constexpr int row_offset = screen_width;     // the register's 40

    retrace_task run() override;
    // the offset 40 on the first @p rows scanlines, from the vertical retrace, and 0 after
    void stretch(int rows) noexcept;

    offset_list m_offsets{screen(), scanlines};
};

void hardware_stretch::stretch(int rows) noexcept {
    const std::span <int> lines = m_offsets.lines();
    const auto shown = static_cast <std::size_t>(std::clamp(rows, 0, scanlines));
    std::fill(lines.begin(), lines.begin() + static_cast <std::ptrdiff_t>(shown), row_offset);
    std::fill(lines.begin() + static_cast <std::ptrdiff_t>(shown), lines.end(), 0);
}

retrace_task hardware_stretch::run() {
    const picture& pcx = gfx_fx2_tiles();
    set_mode_13h();
    set_palette(to_dac_colors(pcx.palette));
    stretch(0);
    draw_image(0, 0, pcx);
    int i = 0;
    co_await wait_key(1);
    do {
        co_await wait_retrace();
        stretch(i + 1);
        ++i;
    } while (!key_pressed() && i != 399);
    stretch(scanlines);
    co_await wait_key(1);
    do {
        co_await wait_retrace();
        stretch(i + 1);
        --i;
    } while (!key_pressed() && i != 0);
    co_await wait_key(1);
}

} // namespace

std::unique_ptr <effect_base> make_hardware_stretch() {
    return std::make_unique <hardware_stretch>();
}

} // namespace demoscene
