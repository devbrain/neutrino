#include "stretchers.hh"
#include "../../bas_pictures.hh"
#include "../../bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief STRETCH by Bas van Gaalen: the 157x41 logo of EXPLORER.INC, its pixels doubled across,
 *        stretched scanline by scanline: each row moves down by a differential sine's step,
 *        rows whose step is 0 left out, and each column bobs by the same sine.
 *
 * The program shows each row of memory on four scanlines, so the first 100 of its 200 rows fill
 * the display. It draws a frame on a screen of its own, waits for the retrace, and copies it
 * over the shown one. Its indices into the sine are words that one step counts up and the other
 * down by two; the sine's 64 entries take their low bits. The program ran until a key; Enter
 * ends it, and it starts again.
 */
class explorer_stretch final : public bas_program {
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
    static constexpr std::array <std::uint8_t, 64> diffsin{
        0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 5, 5, 4, 4, 3, 3,
        4, 4, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 1, 1, 1, 2, 2, 2, 3,
        3, 3, 4, 4, 3, 3, 2, 2, 1, 1, 0, 0, 0, 1, 1, 2, 3, 4, 3, 2, 1, 1, 0, 0};

    retrace_task run() override;

    std::array <std::uint8_t, screen_pixel_count> m_virscr{};
};

retrace_task explorer_stretch::run() {
    setvideo();
    screen().set_max_scan_line(3);
    const indexed_picture& logo = explorer_logo();
    for (std::size_t i = 0; i < logo.palette.size(); ++i) {
        const auto c = logo.palette[i];
        setrgb(static_cast <std::uint8_t>(i), c.r >> 2, c.g >> 2, c.b >> 2);
    }
    cls(m_virscr);
    std::uint16_t idx1 = 0;
    std::uint16_t idx2 = 40;
    do {
        int add = 0;
        for (int y = 0; y < height; ++y) {
            const int offset = diffsin[static_cast <std::size_t>((y + idx1 + idx2) & 0x3f)];
            if (offset > 0) {
                add += offset;
                for (int x = 0; x < width; ++x) {
                    const std::uint8_t col = logo.pixels[static_cast <std::size_t>(y * width + x)];
                    const int bob = diffsin[static_cast <std::size_t>((idx1 + idx2 + x) & 0x3f)];
                    const auto at = static_cast <std::size_t>((add + bob) * screen_width + x + x);
                    m_virscr[at] = col;
                    m_virscr[at + 1] = col;
                }
            }
        }
        co_await vretrace();
        flip(m_virscr, screen().pixels());
        cls(m_virscr);
        ++idx1;
        idx2 = static_cast <std::uint16_t>(idx2 - 2);
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_explorer_stretch() {
    return std::make_unique <explorer_stretch>();
}

} // namespace demoscene
