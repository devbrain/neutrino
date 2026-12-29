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
 * @brief gouraudcube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three axes,
 *        its faces towards the viewer shaded smoothly from corner to corner.
 *
 * Each frame the RETRO model -- the cube of twelve triangles, a normal at each corner pointing
 * out from the middle -- turns on by 2 radians a second about x, y and z and is projected, and
 * the faces facing the viewer are filled far to near on a screen cleared each frame. Each
 * corner's colour is 52 plus 32 times the cosine between its normal and the light, which comes
 * from the viewer, held to 52 to 83, and the colours are blended along the edges and across
 * each row: the program's palette runs from dark reds to pink, so the corners nearest the
 * viewer glow.
 */
class gouraudcube final : public screen_effect {
public:
    gouraudcube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "corner colour = 52 + 32·cos(corner normal, light), blended across the face";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "gouraudcube.cpp: a cube turning, its faces shaded smoothly from corner to corner by the light "
               "from the viewer.";
    }

private:
    void frame() override;

    retro_model m_model = retro_model::load(retro_assets::cube_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

gouraudcube::gouraudcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    // 64 dark reds, then 32 redder and whiter; the bytes wrap as the program's do
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    for (int i = 0; i < 64; ++i) {
        screen().set_palette_color(i, neutrino::color(r, 0, 0));
        ++r;
    }
    for (int i = 64; i < 96; ++i) {
        screen().set_palette_color(i, neutrino::color(r, g, b));
        ++r;
        g = static_cast <std::uint8_t>(g + 11);
        b = static_cast <std::uint8_t>(b + 11);
    }
    m_model.c = 52;
    m_model.cintensity = 32;
    m_model.set_light_source(0, 0, -1);
}

void gouraudcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_gouraud(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_gouraudcube() {
    return std::make_unique <gouraudcube>();
}

} // namespace demoscene
