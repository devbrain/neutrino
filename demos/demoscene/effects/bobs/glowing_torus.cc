#include "bobs.hh"
#include "torus_obj.hh"
#include "../../geometry/retro_model.hh"
#include "../../geometry/sine_table.hh"
#include "../../raster/retro_gfx.hh"
#include "../../screen/screen_effect.hh"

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
 * @brief A glowing torus: its vertices added into the screen as small bobs, and the screen
 *        blurred and dimmed each frame instead of cleared, so the torus trails a fading glow.
 *
 * Twice a frame, at the frame's step and the next, the torus's 100 vertices are turned about all
 * three axes by one angle from 720-step sine and cosine tables and projected, and at each a 5 by
 * 5 bob of weights 0 to 75 is added to the pixels, held at 163. Then every pixel becomes the mean
 * of the four around it less 3, so what the bobs left spreads and dims over the next frames. The
 * angle steps 200 times a second. Colour i is (163·t², 163·t⁷, 163·t⁷), t = i/153: black through
 * red to white.
 *
 * Port notes: dottorus2.cpp by Johan Gardhage (retro-demoeffects). Its sine table holds 0.7 of
 * a sine, so the turns also squash the torus a little, as the program's did; the bob is indexed
 * [x][y], as the program does.
 */
class glowing_torus final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;

public:
    glowing_torus();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x + i, y + j) ← min(c + form(i, j), 163) at each turned vertex; then blur, -3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "dottorus2.cpp: a torus of bobs added into a blurred, fading screen, glowing as it turns.";
    }

private:
    static constexpr int torus = 5;
    static constexpr int k = 15;
    static constexpr int blur = 2;
    static constexpr int colors = 163;
    static constexpr int sine_values = 720;
    // the bob, added into the screen at each vertex; indexed [x][y], as the program does
    static constexpr std::array <std::array <std::uint8_t, torus>, torus> form{{
        {k * 0, k * 3, k * 3, k * 3, k * 0},
        {k * 2, k * 4, k * 4, k * 4, k * 2},
        {k * 3, k * 4, k * 5, k * 4, k * 3},
        {k * 2, k * 4, k * 4, k * 4, k * 2},
        {k * 0, k * 3, k * 3, k * 3, k * 0}}};

    void frame() override;

    std::vector <retro_model::vertex> m_vertices;
    std::array <float, sine_values> m_sin{};
    std::array <float, sine_values> m_cos{};
    double m_frame_counter = 0;
};

glowing_torus::glowing_torus()
    : screen_effect(retro_320x240, frame_start::keep),
      m_vertices(retro_model::load(assets::torus_obj_data()).vertices()) {
    fill_sine_table(m_sin, {.amplitude = 0.7});
    fill_sine_table(m_cos, {.shape = wave::cosine});
    for (int i = 0; i < colors; ++i) {
        const double t = static_cast <double>(i) / (colors - 10);
        const auto r = static_cast <std::uint8_t>(colors * std::exp(2 * std::log(t)));
        const auto g = static_cast <std::uint8_t>(colors * std::exp(7 * std::log(t)));
        screen().set_palette_color(i, neutrino::color(r, g, g));
    }
}

void glowing_torus::frame() {
    const double deltatime = retro_deltatime(time());
    m_frame_counter += deltatime * 200;
    const auto step = static_cast <int>(m_frame_counter);
    const auto pixels = screen().pixels();
    for (int b = 0; b < blur; ++b) {
        const float cosa = m_cos[static_cast <std::size_t>((step + b) % sine_values)];
        const float sina = m_sin[static_cast <std::size_t>((step + b) % sine_values)];
        // the one angle about all three axes
        const retro_turn turn = retro_turn::about_each(cosa, sina);
        for (retro_model::vertex& v : m_vertices) {
            rotate_vertex(v, turn);
            project_vertex(v, 1, screen().centre(), 250);
            for (int y = 0; y < torus; ++y) {
                for (int x = 0; x < torus; ++x) {
                    const auto px = static_cast <int>(v.screen.x + static_cast <float>(x));
                    const auto py = static_cast <int>(v.screen.y + static_cast <float>(y));
                    std::uint8_t& pixel = pixels[static_cast <std::size_t>(py * width + px)];
                    const std::uint8_t shade = form[static_cast <std::size_t>(x)][static_cast <std::size_t>(y)];
                    auto color = static_cast <std::uint8_t>(pixel + shade);
                    if (color > colors) {
                        color = colors;
                    }
                    pixel = color;
                }
            }
        }
    }
    retro_gfx::mean_blur(pixels, retro_gfx::blur_4_taps, 3, retro_gfx::blur_edges::clamp);
}

} // namespace

std::unique_ptr <effect_base> make_glowing_torus() {
    return std::make_unique <glowing_torus>();
}

} // namespace demoscene
