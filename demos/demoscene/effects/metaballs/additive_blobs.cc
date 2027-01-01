#include "metaballs.hh"
#include "../../raster/draw_picture.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Additive blobs: 160 soft dots wander at random, each added to the screen, so the crowd
 *        glows where they overlap.
 *
 * One picture of a blob is made first: 40x40 pixels, each (0.7 - f²)^3.3 · 255 for f, its
 * squared distance from the centre over 400: 78 in the middle, falling to 0 at f = 0.84. Each
 * frame the screen is cleared, every blob steps -2 to 2 at random in x and in y, and its
 * picture is added to the screen where it lies, each sum held at 255; the palette runs from
 * black through blue to white, so overlaps brighten. A blob that has reached an edge goes back
 * to the middle, where all start, and is not drawn that frame.
 *
 * Port notes: blobs.cpp by Johan Gardhage (retro-demoeffects). Past f = 0.84 the program took a
 * power of a negative number, no number, which its cast to a byte turned to 0 on x86.
 */
class additive_blobs final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    additive_blobs();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel += 255·(0.7 - f²)^3.3, f = d²/R², up to 255; x, y += -2..2";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "blobs.cpp: 160 radial blobs wandering at random from the middle, added up where they overlap, "
               "so the crowd glows brightest at its heart.";
    }

private:
    void frame() override;

    static constexpr int count = 160;
    static constexpr int radius = 20;
    static constexpr int diameter = radius * 2;
    glibc_random m_random;
    std::array <std::uint8_t, diameter * diameter> m_blob{};
    std::array <euler::point2i, count> m_blobs{};
};

additive_blobs::additive_blobs()
    : screen_effect(window_320x240, frame_start::clear) {
    for (int i = 0; i < 256; ++i) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(i / 2.5),
                                                      static_cast <std::uint8_t>(i / 1.5),
                                                      static_cast <std::uint8_t>(i)));
    }
    m_blobs.fill(euler::point2i{width / 2 - radius, height / 2 - radius});
    for (int y = 0; y < diameter; ++y) {
        for (int x = 0; x < diameter; ++x) {
            const auto distance = static_cast <float>(euler::length_squared(euler::vec2i{y - radius, x - radius}));
            std::uint8_t value = 0;
            if (distance <= radius * radius) {
                const float fraction = distance / (radius * radius);
                const double base = 0.7 - static_cast <double>(fraction * fraction);
                if (base >= 0) {
                    value = static_cast <std::uint8_t>(std::pow(base, 3.3) * 255.0);
                }
            }
            m_blob[static_cast <std::size_t>(y * diameter + x)] = value;
        }
    }
}

void additive_blobs::frame() {
    for (euler::point2i& b : m_blobs) {
        b.x += random_scaled(m_random, 5) - 2;
        b.y += random_scaled(m_random, 5) - 2;
    }
    const auto pixels = screen().pixels();
    for (euler::point2i& b : m_blobs) {
        if (b.x > 0 && b.x < width - diameter && b.y > 0 && b.y < height - diameter) {
            draw_picture(pixels, width, b.x, b.y, {diameter, diameter, m_blob}, {.op = picture_op::add_saturated});
        } else {
            b = euler::point2i{width / 2 - radius, height / 2 - radius};
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_additive_blobs() {
    return std::make_unique <additive_blobs>();
}

} // namespace demoscene
