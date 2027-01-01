#include "solids.hh"
#include "cube_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <euler/core/types.hh>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Phong shading: a turning cube's normals blended across each face, each pixel lit by its
 *        own, with a highlight in the palette.
 *
 * The cube is twelve triangles with a normal at each corner pointing out from the middle. Each
 * frame, on a cleared screen, it turns on by 2 radians a second about x, y and z and is projected,
 * and the faces facing the viewer are filled far to near. The corners' normals are blended along
 * the edges and across each row, and each pixel's colour is 63 times the cosine between its normal
 * and the light, which comes from the viewer, held to 0 to 62. The 64 colours are made at random:
 * a diffuse part that grows with the cosine and a highlight that grows with its 12th power, so the
 * cube shines where it faces the viewer.
 *
 * Port notes: phongcube.cpp by Johan Gardhage (retro-demoeffects).
 */
class phong_shaded_cube final : public screen_effect {
public:
    phong_shaded_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "colour = 63·cos(n, light), n blended per pixel; palette d·cos + s·cos¹²";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "phongcube.cpp: a cube turning, each pixel shaded by the light from the viewer, from colours "
               "made at random with a highlight.";
    }

private:
    void frame() override;
    void set_random_phong_palette();

    obj_model m_model = obj_model::load(assets::cube_obj_data());
    radian_angles m_angles;
};

phong_shaded_cube::phong_shaded_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    set_random_phong_palette();
    m_model.base_color = 0;
    m_model.shade_count = 63 - m_model.base_color;
    m_model.set_light_source(0, 0, -1);
}

/// RETRO_CreateRandomPhongPalette's 64 colours and exponent 12, set as RETRO_Set6bitPalette
/// sets them: from black, at the cosine 0, to the colour of a face lit nearly straight on. The
/// library seeds the random numbers with the time; here they start from the same seed every run.
void phong_shaded_cube::set_random_phong_palette() {
    glibc_random seeded;
    const auto next = [&seeded](int n) { return static_cast <float>(random_below(seeded, n)); };
    const float red_diffuse = next(20);
    const float red_specular = next(50);
    const float green_diffuse = next(20);
    const float green_specular = next(50);
    const float blue_diffuse = next(20);
    const float blue_specular = next(50);
    float angle = static_cast <float>(euler::constants <double>::half_pi);
    const auto angle_step = static_cast <float>(euler::constants <double>::half_pi / 64);
    for (int i = 0; i < 64; ++i) {
        const float cosine = std::cos(angle);
        // The diffuse part in float, the highlight in double, their sum truncated
        const auto component = [cosine](float diff, float spec, int most) {
            const double value = static_cast <double>(diff * cosine) +
                                 static_cast <double>(spec) * std::pow(static_cast <double>(cosine), 12.0);
            return std::min(static_cast <int>(value), most);
        };
        const int r = component(red_diffuse, red_specular, 31);
        const int g = component(green_diffuse, green_specular, 63);
        const int b = component(blue_diffuse, blue_specular, 31);
        screen().set_palette_color(i, dac_color(r, g, b));
        angle -= angle_step;
    }
}

void phong_shaded_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_phong(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_phong_shaded_cube() {
    return std::make_unique <phong_shaded_cube>();
}

} // namespace demoscene
