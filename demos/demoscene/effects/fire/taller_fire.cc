#include "fires.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/oldskewlish_color.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A taller fire: a mean of four pixels spreads the heat up a row, then the fire is also
 *        moved up a row and dimmed where it is under 128, so it burns taller.
 *
 * Each frame the bottom row is seeded: a pixel is 255 where the next of a table of 4096 random
 * numbers from 0 to 15 is below 6, else the seed's ground colour. Then, top down, each pixel
 * below the top row puts the mean of itself, the two beside it and the one under it a row up.
 * Last, each row from a start row down to the one above the seed takes the row under it, less 1
 * where that is 1 to 127, so below the start row the heat climbs two rows a frame.
 * The colours run from black through navy and red to orange and pale yellow.
 *
 * Port notes: fire by Pierre-Jean Turpeau (oldskewlish). A switches between the sample's two
 * algorithms: its direct one, over a black seed, which also takes 1 from a mean under 32 and
 * moves the rows from the quarter line down; and its pixel-function one, over a seed of 31,
 * which moves them all. The direct one read the row below the screen and wrote the row above
 * it, memory around the backbuffer that held nothing of the fire; here the one reads as 0 and
 * the other is left out. The sample's Enter, which reprograms the CRT for 60 Hz or square
 * pixels, is not ported.
 */
class taller_fire final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    taller_fire();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "f(x, y-1) = (f(x-1, y) + f(x, y) + f(x+1, y) + f(x, y+1)) / 4, "
               "then f(x, y) = f(x, y+1) - [0 < f < 128]";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "fire: a four-pixel mean fire, copied up a row and dimmed to burn taller.";
    }

private:
    static constexpr std::uint8_t max_color_index = 255;
    static constexpr int seed_threshold = 6;
    static constexpr int convection_threshold = 128;
    static constexpr std::size_t rand_lookup_size = 4096;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void draw_direct();
    void draw_by_pixels();
    void make_taller(int from_row);
    [[nodiscard]] bool seeded(int& index) const noexcept;

    glibc_random m_random;
    std::array <std::uint8_t, rand_lookup_size> m_rand_lookup{};
    int m_direct_index = 0;
    int m_pixels_index = 0;
    bool m_direct = true;
};

taller_fire::taller_fire()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    for (std::uint8_t& r : m_rand_lookup) {
        r = static_cast <std::uint8_t>(oldskewlish_int_random(m_random, 0, 15));
    }
    struct gradient {
        int from_index;
        std::uint32_t from_rgb;
        int to_index;
        std::uint32_t to_rgb;
    };
    constexpr std::array <gradient, 5> gradients{{{0, 0x000000, 16, 0x021B3B},
                                                  {16, 0x021B3B, 32, 0xFF1C1C},
                                                  {32, 0xFF1C1C, 96, 0xFF8C00},
                                                  {96, 0xFF8C00, 128, 0xFFFFA0},
                                                  {128, 0xFFFFA0, 255, 0xFFFFA0}}};
    for (const auto& [from_index, from_rgb, to_index, to_rgb] : gradients) {
        screen().set_palette(from_index, oldskewlish_color::linear_gradient(from_index, from_rgb, to_index, to_rgb));
    }
}

void taller_fire::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::a)) {
        m_direct = !m_direct;
    }
}

void taller_fire::frame() {
    if (m_direct) {
        draw_direct();
    } else {
        draw_by_pixels();
    }
}

bool taller_fire::seeded(int& index) const noexcept {
    const bool lit = m_rand_lookup[static_cast <std::size_t>(index)] < seed_threshold;
    index = (index + 1) % static_cast <int>(rand_lookup_size);
    return lit;
}

void taller_fire::draw_direct() {
    const auto pixels = screen().pixels();
    for (int i = 1; i < width - 1; ++i) {
        pixels[static_cast <std::size_t>((height - 1) * width + i)] = seeded(m_direct_index) ? max_color_index : 0;
    }
    // Each pixel's row and the one under it, the mean a row up; the seeded row's under is 0
    mean4_in_place(pixels, width,
                   {.first_row = 1, .end_row = height, .first_column = 1, .end_column = width - 1,
                    .taps = {-1, 0, 1, width}, .store = -width},
                   [](int mean) { return mean > 0 && mean < 32 ? mean - 1 : mean; });
    make_taller(height / 4);
}

void taller_fire::draw_by_pixels() {
    const auto pixels = screen().pixels();
    for (int i = 1; i < width - 1; ++i) {
        pixels[static_cast <std::size_t>((height - 1) * width + i)] =
            seeded(m_pixels_index) ? max_color_index : static_cast <std::uint8_t>(max_color_index / 8);
    }
    mean4_in_place(pixels, width,
                   {.first_row = 1, .end_row = height - 1, .first_column = 1, .end_column = width - 1,
                    .taps = {-1, 0, 1, width}, .store = -width},
                   [](int mean) { return mean; });
    make_taller(0);
}

// "To make it taller": each row from from_row down to the one above the seed takes the row below.
void taller_fire::make_taller(int from_row) {
    const auto pixels = screen().pixels();
    for (int j = from_row; j < height - 1; ++j) {
        for (int i = 1; i < width - 1; ++i) {
            const auto at = static_cast <std::size_t>(j * width + i);
            unsigned value = pixels[at + width];
            if (value > 0 && value < convection_threshold) {
                --value;
            }
            pixels[at] = static_cast <std::uint8_t>(value);
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_taller_fire() {
    return std::make_unique <taller_fire>();
}

} // namespace demoscene
