#include "fires.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief fire by Pierre-Jean Turpeau (oldskewlish): a fire seeded along the bottom row from a
 *        table of random numbers, each pixel the mean of the three beside and the one below it,
 *        then copied up a row from the quarter line down and dimmed where it is under 128, so it
 *        burns taller, under a palette from black through navy and red to pale yellow.
 *
 * A switches between the sample's two algorithms: its direct one, which also dims what is
 * under 32 in the mean, over a black seed; and its pixel-function one over a seed of 31. The
 * direct one read the row below the screen and wrote the row above it, memory around the
 * backbuffer that held nothing of the fire; here the one reads as 0 and the other is left
 * out. The sample's Enter, which reprograms the CRT for 60 Hz or square pixels, is not ported.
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
        const auto ramp = oldskewlish_gfx::linear_gradient(from_index, from_rgb, to_index, to_rgb);
        for (std::size_t k = 0; k < ramp.size(); ++k) {
            screen().set_palette_color(from_index + static_cast <int>(k), oldskewlish_gfx::to_color(ramp[k]));
        }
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
    for (int j = 0; j < height; ++j) {
        for (int i = 1; i < width - 1; ++i) {
            const auto at = static_cast <std::size_t>(j * width + i);
            unsigned value = pixels[at - 1];
            value += pixels[at];
            value += pixels[at + 1];
            value += j + 1 < height ? pixels[at + width] : 0u;
            value >>= 2;
            if (value > 0 && value < 32) {
                --value;
            }
            if (j > 0) {
                pixels[at - width] = static_cast <std::uint8_t>(value);
            }
        }
    }
    make_taller(height / 4);
}

void taller_fire::draw_by_pixels() {
    const auto pixels = screen().pixels();
    for (int i = 1; i < width - 1; ++i) {
        pixels[static_cast <std::size_t>((height - 1) * width + i)] =
            seeded(m_pixels_index) ? max_color_index : static_cast <std::uint8_t>(max_color_index / 8);
    }
    for (int j = 1; j < height - 1; ++j) {
        for (int i = 1; i < width - 1; ++i) {
            const auto at = static_cast <std::size_t>(j * width + i);
            const int value = (pixels[at - 1] + pixels[at] + pixels[at + 1] + pixels[at + width]) >> 2;
            pixels[at - width] = static_cast <std::uint8_t>(value);
        }
    }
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
