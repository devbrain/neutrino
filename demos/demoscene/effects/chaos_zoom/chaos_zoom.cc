#include "chaos_zooms.hh"
#include "../../gallery/effect_base.hh"
#include "../../pictures/picture.hh"
#include "../../raster/pictures.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/oldskewlish_color.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>

#include <euler/complex/complex.hh>
#include <euler/core/types.hh>
#include <euler/vector/vector.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A feedback zoom: each frame the screen is redrawn from itself, turned about half round
 *        and scaled, with noise fed in at its middle, so what was drawn spirals outwards.
 *
 * Each frame a 4x4 block of random colours goes at the screen's middle, from the next of 64
 * segments of 4 entries, so the colours run round the palette. Then each pixel p, row by row,
 * takes the pixel at c + s·R(θ)·(p - c) about the middle c, held to the screen's edges, with
 * θ = π + 0.1·sin(0.6t)·cos(0.9t) and s = 0.98 + 0.02·sin(0.75t) + 0.01·cos(1.5t) at t seconds,
 * which keeps s between 0.95 and 0.995. As s is below 1, each pixel is read from nearer the
 * middle, so the noise streams outwards. The copy is in place, row by row from the top: the top
 * half reads the bottom half, not yet redrawn, turned half round; the bottom half then reads the
 * top half just written, so each frame it becomes its own last picture scaled by s² and turned
 * by twice θ's swing about π. The two halves stay each other's half turn, so no flip shows, and
 * the swing winds the streams into a spiral. The palette is one of two cosine gradients, entry 0
 * black.
 *
 * Port notes: chaoszm by Pierre-Jean Turpeau (oldskewlish). The angle and scale are worked out
 * in the sample's mix of floats and doubles. P swaps the palette.
 */
class chaos_zoom_effect final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    chaos_zoom_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "p ← p(R(π + 0.1·sin 0.6t·cos 0.9t)·s·(x, y)), s = 0.98 + 0.02·sin 0.75t + 0.01·cos 1.5t";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "chaoszm: each frame the screen turned half round and scaled back into itself, fed with noise "
               "at its middle in colours running round a cosine palette.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void swap_palette();

    static constexpr int noise_size = 4;
    glibc_random m_random;
    picture m_noise{.width = noise_size, .height = noise_size,
                    .pixels = std::vector <std::uint8_t>(static_cast <std::size_t>(noise_size * noise_size))};
    bool m_alternate = false;
    int m_color_segment = 0;
};

chaos_zoom_effect::chaos_zoom_effect()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    swap_palette();
}

void chaos_zoom_effect::swap_palette() {
    const auto f = [](double v) { return static_cast <float>(v); };
    m_alternate = !m_alternate;
    const std::array <euler::vec3f, 4> params =
        m_alternate ? std::array <euler::vec3f, 4>{{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
                                                    {f(1.0), f(1.0), f(0.5)}, {f(0.0), f(0.9), f(0.3)}}}
                    : std::array <euler::vec3f, 4>{{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
                                                    {f(1.0), f(1.0), f(1.0)}, {f(0.0), f(0.1), f(0.2)}}};
    screen().set_palette(0, oldskewlish_color::trigonometric_gradient(0, 255, params));
    screen().set_palette_color(0, neutrino::color(0x00, 0x00, 0x00));
}

void chaos_zoom_effect::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        swap_palette();
    }
}

void chaos_zoom_effect::frame() {
    const std::uint32_t milliseconds = oldskewlish_milliseconds(time());
    const auto elapsed_time = static_cast <float>(static_cast <double>(static_cast <float>(milliseconds)) * 0.001);
    m_color_segment = (m_color_segment + 1) % 64;
    const int color1 = 1 + m_color_segment * 4;
    const int color2 = std::min(m_color_segment * 4 + 4, 255);
    for (std::uint8_t& pixel : m_noise.pixels) {
        pixel = static_cast <std::uint8_t>(oldskewlish_int_random(m_random, color1, color2));
    }
    const auto buffer = screen().pixels();
    draw_picture(buffer, width, (width - m_noise.width) / 2, (height - m_noise.height) / 2, m_noise);

    const auto d = [](float v) { return static_cast <double>(v); };
    const auto scale = static_cast <float>(d(.98f) + d(.02f) * std::sin(d(elapsed_time * .75f)) +
                                           d(.01f) * std::cos(d(elapsed_time * 1.5f)));
    const auto rotation = static_cast <float>(euler::constants <double>::pi +
                                              d(0.1f) * std::sin(d(elapsed_time * 0.6f)) *
                                                  std::cos(d(elapsed_time * 0.9f)));
    const auto turn = euler::complex <double>::polar(d(scale), d(rotation));
    const auto scaled_cos = static_cast <float>(turn.real());
    const auto scaled_sin = static_cast <float>(turn.imag());
    constexpr int center_x = width >> 1;
    constexpr int center_y = height >> 1;
    for (int j = 0; j < height; ++j) {
        const int py = j - center_y;
        for (int i = 0; i < width; ++i) {
            const int px = i - center_x;
            const auto fx = static_cast <float>(px);
            const auto fy = static_cast <float>(py);
            int x = static_cast <int>(static_cast <float>(center_x) + fx * scaled_cos - fy * scaled_sin);
            int y = static_cast <int>(static_cast <float>(center_y) + fx * scaled_sin + fy * scaled_cos);
            x = std::clamp(x, 0, width - 1);
            y = std::clamp(y, 0, height - 1);
            buffer[static_cast <std::size_t>(j * width + i)] = buffer[static_cast <std::size_t>(y * width + x)];
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_chaos_zoom() {
    return std::make_unique <chaos_zoom_effect>();
}

} // namespace demoscene
