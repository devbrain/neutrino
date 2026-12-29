#include "stretchers.hh"
#include "../../assets/bas_logo.hh"
#include "../../runtime/bas_program.hh"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT4 by Bas van Gaalen ("Bitmap effect, no4, Stretcher!"): the 102x32 logo at the screen's foot
 *        pulled down like an accordion. From the screen's last row up to the logo's first, a
 *        retrace after each 50 ms delay, one row's 104 pixels under the logo are copied over all
 *        the rows below it, so the logo's rows stretch down one after the other until its top
 *        one fills the rest.
 *
 * The program draws the logo's columns from 1, as it reads them, and copies the rows four bytes
 * at a time from column 110. After its last row it ended; it starts again.
 */
class effect4_stretcher final : public bas_program {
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

retrace_task effect4_stretcher::run() {
    set_mode_13h();
    // InstallColors
    set_palette(bas_logo::palette());
    // PutPicture
    const std::span <std::uint8_t> pixels = screen().pixels();
    const auto& picture = bas_logo::pixels();
    for (int x = 1; x <= bas_logo::width; ++x) {
        for (int y = 0; y < bas_logo::height; ++y) {
            pixels[static_cast <std::size_t>((y + 150) * screen_width + x + left)] =
                picture[static_cast <std::size_t>(y * bas_logo::width + x)];
        }
    }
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

std::unique_ptr <effect_base> make_effect4_stretcher() {
    return std::make_unique <effect4_stretcher>();
}

} // namespace demoscene
