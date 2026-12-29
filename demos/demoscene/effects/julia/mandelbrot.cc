#include "julias.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief mandelbrot by Johan Gardhage (retro-demoeffects): the Mandelbrot set, up to 255
 *        iterations a pixel, zooming in faster each frame as it drifts left along the set's
 *        edge, coloured by the iteration count from the 32nd entry of the VGA's palette on.
 *
 * Points that never leave get 287 counts, clamped to 255 by the program, the brightest.
 * The zoom grows by a factor each frame, so after a few thousand frames it passes what a
 * double resolves and the picture breaks into blocks, as the program's did.
 */
class mandelbrot final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    mandelbrot();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "z ← z² + c, c = (1.5·(x - 160) / (160·zoom) + mₓ) + i·(y - 120) / (120·zoom)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "mandelbrot.cpp: the Mandelbrot set, zooming ever faster into its edge as it drifts left.";
    }

private:
    static constexpr int max_iterations = 255;

    void frame() override;

    double m_zoom = 1;
    double m_zoom_speed = 0.005f;           // a float constant in the program
    double m_move_x = -0.5;
    double m_move_y = 0;
};

mandelbrot::mandelbrot()
    : screen_effect(retro_320x240, frame_start::clear) {
    const neutrino::palette vga = neutrino::vga_palette();
    for (int i = 0; i < 256; ++i) {
        const auto c = vga.get_color(static_cast <std::size_t>(i));
        screen().set_palette_color(i, neutrino::color(c.r, c.g, c.b));
    }
}

void mandelbrot::frame() {
    const auto pixels = screen().pixels();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double pr = 1.5 * (x - width / 2) / (0.5 * m_zoom * width) + m_move_x;
            const double pi = (y - height / 2) / (0.5 * m_zoom * height) + m_move_y;
            double re = 0;
            double im = 0;
            int iterations = 0;
            for (int i = 0; i < max_iterations; ++i) {
                const double old_re = re;
                const double old_im = im;
                re = old_re * old_re - old_im * old_im + pr;
                im = 2 * old_re * old_im + pi;
                if (re * re + im * im > 4) {
                    break;
                }
                ++iterations;
            }
            pixels[static_cast <std::size_t>(y * width + x)] =
                static_cast <std::uint8_t>(std::min(iterations + 32, 255));
        }
    }
    m_zoom += m_zoom_speed;
    m_zoom_speed *= 1.005;
    m_move_x -= 0.0050109f / m_zoom;
}

} // namespace

std::unique_ptr <effect_base> make_mandelbrot() {
    return std::make_unique <mandelbrot>();
}

} // namespace demoscene
