#include "solids.hh"
#include "cube_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Flat shading: each face of a turning cube filled in one green, as bright as the cosine
 *        between its normal and the light.
 *
 * Each frame, on a cleared screen, the cube of twelve triangles turns on by 2 radians a second
 * about x, y and z and is projected, and the faces facing the viewer are filled far to near. A
 * face's colour is 64 times the cosine between its normal and the light, which comes from the
 * viewer, held to 0 to 63: of the palette's 64 greens, from dark to mid green, so a face is the
 * brighter the more squarely it faces the viewer.
 *
 * Port notes: flatshadedcube.cpp by Johan Gardhage (retro-demoeffects).
 */
class flat_shaded_cube final : public screen_effect {
public:
    flat_shaded_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "colour = 64·cos(face normal, light), the light from the viewer";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "flatshadedcube.cpp: a cube turning, each face filled in one green, the brighter the more it "
               "faces the light from the viewer.";
    }

private:
    void frame() override;

    obj_model m_model = obj_model::load(assets::cube_obj_data());
    radian_angles m_angles;
};

flat_shaded_cube::flat_shaded_cube()
    : screen_effect(window_320x240, frame_start::clear) {
    // 64 greens, the float truncated to a byte
    const float p = 1.8f;
    const float d = 4;
    float r = d;
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, neutrino::color(0, static_cast <std::uint8_t>(r), 0));
        r = r + p;
    }
    m_model.shade_count = 64;
    m_model.set_light_source(0, 0, -1);
}

void flat_shaded_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_flat_shaded(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_flat_shaded_cube() {
    return std::make_unique <flat_shaded_cube>();
}

} // namespace demoscene
