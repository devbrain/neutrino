#include "bobs.hh"
#include "../../assets/retro_assets.hh"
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
 * @brief dottorus2 by Johan Gardhage (retro-demoeffects): the 100 vertices of a torus as 5x5
 *        bobs added into the screen, turned about all three axes by one angle, twice a frame a
 *        step apart, and the screen blurred and dimmed each frame and never cleared, so the
 *        torus glows and smears as it turns.
 *
 * The bobs are added where the screen already is, held to the palette's 163 colours; the
 * colours run from black through red to white.
 */
class glowing_torus final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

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
      m_vertices(retro_model::load(retro_assets::torus_obj).vertices()) {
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
            project_vertex(v, 1, width / 2, height / 2, 250);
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
