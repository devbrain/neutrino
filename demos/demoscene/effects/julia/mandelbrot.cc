#include "julias.hh"
#include "../../screen/screen_effect.hh"

#include <neutrino/video/image/palette.hh>

#include <euler/complex/complex.hh>
#include <euler/math/basic.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A Mandelbrot zoom: each pixel's c is iterated from z = 0 by z → z² + c, the steps
 *        before |z| passes 2 pick its colour, and the window shrinks ever faster.
 *
 * On the 320x240 screen c = (1.5·(x - 160)/(160·zoom) + mₓ) + i·(y - 120)/(120·zoom). A pixel
 * takes at most 255 steps, and its colour is the VGA's default palette entry of the steps plus
 * 32, held to 255, so the set itself is entry 255. Each frame the zoom grows by a speed that
 * itself grows by 0.5%, and mₓ moves left by 0.0050109/zoom, so the view drifts left along the
 * set's edge. After a few thousand frames the zoom passes what a double resolves and the picture
 * breaks into blocks.
 *
 * Port notes: mandelbrot.cpp by Johan Gardhage (retro-demoeffects); its zoom speed and drift are
 * float constants, kept so; the blocks at the end are its own.
 */
class mandelbrot final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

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
    : screen_effect(window_320x240, frame_start::clear) {
    screen().set_palette(neutrino::vga_palette());
}

void mandelbrot::frame() {
    const auto pixels = screen().pixels();
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const euler::complex <double> c(1.5 * (x - width / 2) / (0.5 * m_zoom * width) + m_move_x,
                                            (y - height / 2) / (0.5 * m_zoom * height) + m_move_y);
            euler::complex <double> z;
            int iterations = 0;
            for (int i = 0; i < max_iterations; ++i) {
                z = z * z + c;
                if (z.norm() > 4) {
                    break;
                }
                ++iterations;
            }
            pixels[static_cast <std::size_t>(y * width + x)] =
                static_cast <std::uint8_t>(euler::min(iterations + 32, 255));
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
