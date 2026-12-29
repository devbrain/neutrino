#include "lissajous.hh"
#include "../../runtime/bas_program.hh"
#include "../../text/text_mode_canvas.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

// DOTS3's sine table: 1000 steps of two turns, 16 to 184
constexpr std::array <std::uint8_t, 1001> sine_table{
    100, 100, 100, 100, 100, 100, 99, 99, 99, 99, 98, 98, 98, 97, 97, 96, 96, 95, 95, 94,
    94, 93, 92, 92, 91, 90, 89, 88, 88, 87, 86, 85, 84, 83, 82, 81, 80, 79, 78, 77,
    76, 75, 74, 73, 72, 71, 69, 68, 67, 66, 65, 64, 63, 61, 60, 59, 58, 57, 55, 54,
    53, 52, 51, 50, 48, 47, 46, 45, 44, 43, 42, 41, 39, 38, 37, 36, 35, 34, 33, 32,
    32, 31, 30, 29, 28, 27, 26, 26, 25, 24, 23, 23, 22, 22, 21, 20, 20, 19, 19, 19,
    18, 18, 17, 17, 17, 17, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 17, 17,
    17, 17, 18, 18, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 24, 24, 25, 26, 27, 27,
    28, 29, 30, 31, 32, 33, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68,
    69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 81, 82, 83, 84, 85, 85, 86,
    87, 88, 88, 89, 90, 90, 91, 91, 92, 92, 93, 93, 94, 94, 95, 95, 95, 96, 96, 97,
    97, 97, 97, 98, 98, 98, 98, 99, 99, 99, 99, 99, 99, 99, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 101, 101, 101, 101, 101, 101, 101, 102, 102, 102, 102, 103, 103,
    103, 103, 104, 104, 105, 105, 105, 106, 106, 107, 107, 108, 108, 109, 109, 110, 110, 111, 112, 112,
    113, 114, 115, 115, 116, 117, 118, 119, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130,
    131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 145, 146, 147, 148, 149, 150, 151,
    152, 153, 154, 155, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 167, 168, 169, 170, 171,
    172, 173, 173, 174, 175, 176, 176, 177, 178, 178, 179, 179, 180, 180, 181, 181, 182, 182, 182, 183,
    183, 183, 183, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 183, 183, 183, 183, 182,
    182, 181, 181, 181, 180, 180, 179, 178, 178, 177, 177, 176, 175, 174, 174, 173, 172, 171, 170, 169,
    168, 168, 167, 166, 165, 164, 163, 162, 161, 159, 158, 157, 156, 155, 154, 153, 152, 150, 149, 148,
    147, 146, 145, 143, 142, 141, 140, 139, 137, 136, 135, 134, 133, 132, 131, 129, 128, 127, 126, 125,
    124, 123, 122, 121, 120, 119, 118, 117, 116, 115, 114, 113, 112, 112, 111, 110, 109, 108, 108, 107,
    106, 106, 105, 105, 104, 104, 103, 103, 102, 102, 102, 101, 101, 101, 101, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 101, 101, 101, 101, 102, 102, 102, 103, 103, 104, 104, 105, 105, 106,
    106, 107, 108, 108, 109, 110, 111, 112, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123,
    124, 125, 126, 127, 128, 129, 131, 132, 133, 134, 135, 136, 137, 139, 140, 141, 142, 143, 145, 146,
    147, 148, 149, 150, 152, 153, 154, 155, 156, 157, 158, 159, 161, 162, 163, 164, 165, 166, 167, 168,
    168, 169, 170, 171, 172, 173, 174, 174, 175, 176, 177, 177, 178, 178, 179, 180, 180, 181, 181, 181,
    182, 182, 183, 183, 183, 183, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 184, 183, 183,
    183, 183, 182, 182, 182, 181, 181, 180, 180, 179, 179, 178, 178, 177, 176, 176, 175, 174, 173, 173,
    172, 171, 170, 169, 168, 167, 167, 166, 165, 164, 163, 162, 161, 160, 159, 158, 157, 155, 154, 153,
    152, 151, 150, 149, 148, 147, 146, 145, 143, 142, 141, 140, 139, 138, 137, 136, 135, 134, 133, 132,
    131, 130, 129, 128, 127, 126, 125, 124, 123, 122, 121, 120, 119, 119, 118, 117, 116, 115, 115, 114,
    113, 112, 112, 111, 110, 110, 109, 109, 108, 108, 107, 107, 106, 106, 105, 105, 105, 104, 104, 103,
    103, 103, 103, 102, 102, 102, 102, 101, 101, 101, 101, 101, 101, 101, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 99, 99, 99, 99, 99, 99, 99, 98, 98, 98, 98, 97, 97,
    97, 97, 96, 96, 95, 95, 95, 94, 94, 93, 93, 92, 92, 91, 91, 90, 90, 89, 88, 88,
    87, 86, 85, 85, 84, 83, 82, 81, 81, 80, 79, 78, 77, 76, 75, 74, 73, 72, 71, 70,
    69, 68, 67, 66, 65, 64, 63, 62, 61, 60, 59, 58, 57, 55, 54, 53, 52, 51, 50, 49,
    48, 47, 46, 45, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 33, 32, 31, 30, 29,
    28, 27, 27, 26, 25, 24, 24, 23, 22, 22, 21, 21, 20, 20, 19, 19, 18, 18, 18, 17,
    17, 17, 17, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 17, 17, 17, 17, 18,
    18, 19, 19, 19, 20, 20, 21, 22, 22, 23, 23, 24, 25, 26, 26, 27, 28, 29, 30, 31,
    32, 32, 33, 34, 35, 36, 37, 38, 39, 41, 42, 43, 44, 45, 46, 47, 48, 50, 51, 52,
    53, 54, 55, 57, 58, 59, 60, 61, 63, 64, 65, 66, 67, 68, 69, 71, 72, 73, 74, 75,
    76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 88, 89, 90, 91, 92, 92, 93,
    94, 94, 95, 95, 96, 96, 97, 97, 98, 98, 98, 99, 99, 99, 99, 100, 100, 100, 100, 100,
    100
};

// its colour ramps, one picked at random a run
constexpr std::array <std::array <std::uint8_t, 18>, 7> ramps{{
    {3, 3, 11, 3, 11, 11, 15, 11, 15, 15, 7, 15, 7, 7, 8, 7, 8, 8},
    {8, 8, 7, 8, 7, 7, 15, 7, 15, 15, 7, 15, 7, 7, 8, 7, 8, 8},
    {1, 1, 9, 1, 9, 9, 11, 9, 11, 11, 9, 11, 9, 9, 1, 9, 1, 1},
    {4, 4, 12, 4, 12, 12, 15, 12, 15, 15, 12, 15, 12, 12, 4, 12, 4, 4},
    {3, 3, 11, 3, 11, 11, 15, 11, 15, 15, 11, 15, 11, 11, 3, 11, 3, 3},
    {3, 3, 11, 3, 11, 11, 15, 11, 15, 15, 10, 15, 10, 10, 2, 10, 2, 2},
    {4, 4, 12, 4, 12, 12, 15, 12, 15, 15, 11, 15, 11, 11, 3, 11, 3, 3}}};

/**
 * @brief DOTS3 by Bas van Gaalen: a parallax screensaver, "run a few times to see all". A
 *        figure of 361 to 703 dots on a sine table, across and down at two random ratios,
 *        striped in one of seven colour ramps, moved a step a retrace, with " press a key "
 *        jumping to a random place every 150 retraces.
 *
 * Its random numbers are seeded from the time of day, so each run picks another figure; here
 * the run's time of day starts at 12:00:00.00, so the first run's figure is always the same,
 * and Enter, which ends a run, rolls the next. The dots never cover the text: a dot over the
 * text's colour is neither drawn nor cleared. SCRSAVER is the same program on crt.
 */
class dot_figures final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P(i) = (s(x + a·i) + 50, s(y + b·i)), a, b random in 1..8, b + 1 if b = a; s a sine of 1000 steps";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "DOTS3: a random figure of striped dots on a sine table, rolled again on Enter.";
    }

private:
    static constexpr int x_speed = 1;
    static constexpr int y_speed = 1;
    static constexpr std::uint8_t text_color = 31;
    static constexpr int ramp_size = 18;
    static constexpr std::string_view prompt = " press a key ";

    retrace_task run() override;
    // writetxt: the text in the 8x8 font, its first character 8 pixels right of (x, y), only
    // its lit pixels drawn
    void write_text(std::string_view text, int x, int y, std::uint8_t color);

    std::vector <std::uint8_t> m_font = rom_font(text_mode::vga_80x50);  // usefont := font8x8
};

void dot_figures::write_text(std::string_view text, int x, int y, std::uint8_t color) {
    const auto pixels = screen().pixels();
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto glyph = static_cast <std::size_t>(static_cast <unsigned char>(text[i])) * 8;
        const int left = x + static_cast <int>(i + 1) * 8;
        for (int j = 0; j < 8; ++j) {
            for (int k = 0; k < 8; ++k) {
                if (((m_font[glyph + static_cast <std::size_t>(j)] << k) & 0x80) != 0) {
                    pixels[static_cast <std::size_t>((y + j) * 320 + left + k)] = color;
                }
            }
        }
    }
}

retrace_task dot_figures::run() {
    set_mode_13h();
    randomize();
    const int dot_count = (20 + random(20)) * ramp_size + 1;
    const auto ramp = static_cast <std::size_t>(random(7));
    const int x_step = 1 + random(8);
    int y_step = 1 + random(8);
    if (y_step == x_step) {
        ++y_step;
    }
    int x = 0;
    int y = 0;
    int countdown = 1;
    int text_x = 0;
    int text_y = 0;
    const auto pixels = screen().pixels();
    const auto s = [](int i) { return static_cast <int>(sine_table[static_cast <std::size_t>(i % 1000)]); };
    do {
        co_await wait_retrace();
        for (int i = 0; i < dot_count; ++i) {
            const auto clear_at = static_cast <std::size_t>(s(x + i * x_step) + 50 + s(y + i * y_step) * 320);
            const auto draw_at =
                static_cast <std::size_t>(s(x + x_speed + i * x_step) + 50 + s(y + y_speed + i * y_step) * 320);
            if (pixels[clear_at] != text_color) {
                pixels[clear_at] = 0;
            }
            if (pixels[draw_at] != text_color) {
                pixels[draw_at] = ramps[ramp][static_cast <std::size_t>(i % ramp_size)];
            }
        }
        x = (x + x_speed) % 1000;
        y = (y + y_speed) % 1000;
        if (--countdown == 0) {
            write_text(prompt, text_x, text_y, 0);
            text_x = 50 + random(132);
            text_y = 50 + random(100);
            write_text(prompt, text_x, text_y, text_color);
            countdown = 150;
        }
    } while (!key_pressed());
}

} // namespace

std::unique_ptr <effect_base> make_dot_figures() {
    return std::make_unique <dot_figures>();
}

} // namespace demoscene
