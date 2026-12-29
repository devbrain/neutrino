#include "glenzes.hh"
#include "../../assets/retro_assets.hh"
#include "../../geometry/retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief glenzshadedcube.cpp by Johan Gardhage (retro-demoeffects): a glenz cube -- every face
 *        drawn, each one's colour added to what is under it -- turning about three axes and lit
 *        from the viewer, a face turned away from the screen at half the light.
 *
 * Each frame the RETRO model -- the cube of six squares -- turns on by 2 radians a second about
 * x, y and z and is projected, and all its faces are added far to near to a screen cleared each
 * frame. A face's colour is 30 plus 64 times the cosine between its normal and the light, half
 * the cosine for a face turned away, held to 0 to 93, so where a front face covers a back one
 * the two add up. The program's palette is 120 purples from entry 8, their red 15 below their
 * blue; the first seven reds, below 0, are the low bytes of their integers, as the x86 build
 * turns a negative float into a byte, which C leaves undefined.
 */
class glenzshadedcube final : public screen_effect {
public:
    glenzshadedcube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel += 30 + 64·cos(face normal, light), half the cosine for a face turned away";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "glenzshadedcube.cpp: a cube of translucent purple faces lit from the viewer, its back faces at "
               "half the light.";
    }

private:
    void frame() override;

    retro_model m_model = retro_model::load(retro_assets::cube4_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

glenzshadedcube::glenzshadedcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    // 8-128 purple
    const float p = 0.8f;
    const float d = 10;
    float r = d;
    for (int i = 8; i < 128; ++i) {
        const auto red = static_cast <std::uint8_t>(static_cast <int>(r - 15));
        screen().set_palette_color(i, neutrino::color(red, 0, static_cast <std::uint8_t>(r)));
        r += p;
    }
    for (std::size_t i = 0; i < m_model.faces().size(); ++i) {
        m_model.set_face_color(i, 30);
    }
    m_model.c = 0;
    m_model.cintensity = 64;
    m_model.set_light_source(0, 0, -1);
}

void glenzshadedcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_glenz_shaded(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_glenzshadedcube() {
    return std::make_unique <glenzshadedcube>();
}

} // namespace demoscene
