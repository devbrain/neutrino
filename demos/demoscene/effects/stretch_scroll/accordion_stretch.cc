#include "stretchers.hh"
#include "../../pictures/explorer_logo_small.hh"
#include "../../runtime/pascal_program.hh"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A logo pulled down like an accordion: each of its rows in turn copied over all the rows
 *        below it.
 *
 * The 102x32 logo sits at rows 150 to 181. From the screen's last row up to the logo's first, a
 * row at a time, 50 ms and a retrace apart, the row's 104 pixels from column 110 are copied over
 * every row below it, so the logo's rows stretch down one after the other, from its last, until
 * its top row fills the rest.
 *
 * Port notes: EFFECT4 by Bas van Gaalen ("Bitmap effect, no4, Stretcher!"). It draws the logo's
 * columns from 1, as it reads them, and copies the rows four bytes at a time.
 */
class accordion_stretch final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "for j = 199 down to 150: rows j..199 ← row j, a retrace after each 50 ms";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "EFFECT4: the 102x32 logo pulled down like an accordion, its rows one by one from the last.";
    }

private:
    static constexpr int left = 110;            // the copied rows' first column
    static constexpr int copied = 26 * 4;       // their pixels: 26 double words

    retrace_task run() override;
};

retrace_task accordion_stretch::run() {
    set_mode_13h();
    // InstallColors
    set_palette(explorer_logo_small::palette());
    // PutPicture
    const std::span <std::uint8_t> pixels = screen().pixels();
    explorer_logo_small::put(pixels, left, 150);
    for (int from_y = screen_height - 1; from_y >= 150; --from_y) {
        co_await delay(50);
        co_await wait_retrace();
        const std::uint8_t* source = &pixels[static_cast <std::size_t>(from_y * screen_width + left)];
        for (int to_y = screen_height - 1; to_y >= from_y; --to_y) {
            std::memmove(&pixels[static_cast <std::size_t>(to_y * screen_width + left)], source, copied);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_accordion_stretch() {
    return std::make_unique <accordion_stretch>();
}

} // namespace demoscene
