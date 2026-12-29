#include "bobs.hh"
#include "../../assets/retro_assets.hh"
#include "../../raster/retro_gfx.hh"
#include "../../geometry/retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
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
    for (int i = 0; i < sine_values; ++i) {
        const double angle = i * 2 * std::numbers::pi / sine_values;
        m_sin[static_cast <std::size_t>(i)] = static_cast <float>(std::sin(angle) * 0.7);
        m_cos[static_cast <std::size_t>(i)] = static_cast <float>(std::cos(i * 2 * std::numbers::pi / sine_values));
    }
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
        for (retro_model::vertex& v : m_vertices) {
            // RETRO_RotateVertex: about x, then y, then z, by the one angle
            v.ry = v.y * cosa - v.z * sina;
            v.rz = v.y * sina + v.z * cosa;
            v.rx = v.x * cosa + v.rz * sina;
            v.rz = v.x * -sina + v.rz * cosa;
            const float tmpx = v.rx * cosa - v.ry * sina;
            v.ry = v.rx * sina + v.ry * cosa;
            v.rx = tmpx;
            // RETRO_ProjectVertex at scale 1, the eye 250 away
            constexpr float scale = 1;
            constexpr int eye = 250;
            v.sx = static_cast <float>(width / 2) + (scale * v.rx * eye) / (scale * v.rz + eye);
            v.sy = static_cast <float>(height / 2) + (scale * v.ry * eye) / (scale * v.rz + eye);
            for (int y = 0; y < torus; ++y) {
                for (int x = 0; x < torus; ++x) {
                    const auto px = static_cast <int>(v.sx + static_cast <float>(x));
                    const auto py = static_cast <int>(v.sy + static_cast <float>(y));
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
    retro_gfx::blur_4(pixels, 3);
}

} // namespace

std::unique_ptr <effect_base> make_glowing_torus() {
    return std::make_unique <glowing_torus>();
}

} // namespace demoscene
