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
class phongcube final : public screen_effect {
public:
    phongcube();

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

phongcube::phongcube()
    : screen_effect(window_320x240, frame_start::clear) {
    set_random_phong_palette();
    m_model.base_color = 0;
    m_model.shade_count = 63 - m_model.base_color;
    m_model.set_light_source(0, 0, -1);
}

/// RETRO_CreateRandomPhongPalette's 64 colours and exponent 12, set as RETRO_Set6bitPalette
/// sets them: from black, at the cosine 0, to the colour of a face lit nearly straight on. The
/// library seeds the random numbers with the time; here they start from the same seed every run.
void phongcube::set_random_phong_palette() {
    glibc_random seeded;
    const auto next = [&seeded](int n) { return static_cast <float>(seeded.rand() % n); };
    const float rdiff = next(20);
    const float rspec = next(50);
    const float gdiff = next(20);
    const float gspec = next(50);
    const float bdiff = next(20);
    const float bspec = next(50);
    float angle = static_cast <float>(euler::constants <double>::half_pi);
    const auto angledelta = static_cast <float>(euler::constants <double>::half_pi / 64);
    for (int i = 0; i < 64; ++i) {
        const float cosine = std::cos(angle);
        // The diffuse part in float, the highlight in double, their sum truncated
        const auto component = [cosine](float diff, float spec, int most) {
            const double value = static_cast <double>(diff * cosine) +
                                 static_cast <double>(spec) * std::pow(static_cast <double>(cosine), 12.0);
            return std::min(static_cast <int>(value), most);
        };
        const int r = component(rdiff, rspec, 31);
        const int g = component(gdiff, gspec, 63);
        const int b = component(bdiff, bspec, 31);
        screen().set_palette_color(i, dac_color(r, g, b));
        angle -= angledelta;
    }
}

void phongcube::frame() {
    const double deltatime = seconds_since_last_frame(time());
    m_angles.advance(deltatime);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_phong(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_phongcube() {
    return std::make_unique <phongcube>();
}

} // namespace demoscene
