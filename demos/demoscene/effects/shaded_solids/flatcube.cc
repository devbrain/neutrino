#include "solids.hh"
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
 * @brief flatcube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three axes,
 *        the faces towards the viewer filled each in a green of its own.
 *
 * Each frame the RETRO model turns on by 2 radians a second about x, y and z and is projected,
 * and the faces facing the viewer, those whose corners go round anticlockwise on the screen,
 * are filled far to near on a screen cleared each frame: face i in colour 15 + i, six dark
 * greens of the program's 32, each a little lighter than the one before.
 */
class flatcube final : public screen_effect {
public:
    flatcube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face i in colour 15 + i; colour k green 4 + 2.8·k";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "flatcube.cpp: a cube turning, each face filled in a flat green of its own, the faces turned "
               "away left out.";
    }

private:
    void frame() override;

    retro_model m_model = retro_model::load(retro_assets::cube4_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

flatcube::flatcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    // 32 greens, the float truncated to a byte
    const float p = 2.8f;
    float r = 4;
    for (int i = 0; i < 32; ++i) {
        screen().set_palette_color(i, neutrino::color(0, static_cast <std::uint8_t>(r), 0));
        r = r + p;
    }
    for (std::size_t i = 0; i < m_model.faces().size(); ++i) {
        m_model.set_face_color(i, static_cast <int>(i) + 15);
    }
}

void flatcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_flat(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_flatcube() {
    return std::make_unique <flatcube>();
}

} // namespace demoscene
