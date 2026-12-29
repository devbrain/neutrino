#include "solids.hh"
#include "../../assets/retro_assets.hh"
#include "../../geometry/retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief flatshadedcube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three
 *        axes, each face towards the viewer filled in a green as bright as the light on it.
 *
 * Each frame the RETRO model -- the cube of twelve triangles -- turns on by 2 radians a second
 * about x, y and z and is projected, and the faces facing the viewer are filled far to near on
 * a screen cleared each frame. A face's colour is 64 times the cosine between its normal and
 * the light, which comes from the viewer, held to 0 to 63: of the program's 64 greens, from
 * dark to mid green, a face is the brighter the more squarely it faces the viewer.
 */
class flatshadedcube final : public screen_effect {
public:
    flatshadedcube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "colour = 64·cos(face normal, light), the light from the viewer";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "flatshadedcube.cpp: a cube turning, each face filled in one green, the brighter the more it "
               "faces the light from the viewer.";
    }

private:
    void frame() override;

    retro_model m_model = retro_model::load(retro_assets::cube_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

flatshadedcube::flatshadedcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    // 64 greens, the float truncated to a byte
    const float p = 1.8f;
    const float d = 4;
    float r = d;
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, neutrino::color(0, static_cast <std::uint8_t>(r), 0));
        r = r + p;
    }
    m_model.cintensity = 64;
    m_model.set_light_source(0, 0, -1);
}

void flatshadedcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_flat_shaded(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_flatshadedcube() {
    return std::make_unique <flatshadedcube>();
}

} // namespace demoscene
