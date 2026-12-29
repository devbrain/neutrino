#include "solids.hh"
#include "../../assets/retro_assets.hh"
#include "../../geometry/retro_model.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief hiddenlinecube.cpp by Johan Gardhage (retro-demoeffects): a wireframe cube turning
 *        about three axes, only the edges of the faces towards the viewer drawn.
 *
 * Each frame the RETRO model turns on by 2 radians a second about x, y and z and is projected.
 * A face faces the viewer where its corners go round anticlockwise on the screen; those faces
 * are sorted far to near and their edges drawn in colour 1, on a screen cleared each frame. The
 * program picks colour 1 at random at its start; a port starts from the same random numbers
 * every run.
 */
class hiddenlinecube final : public screen_effect {
public:
    hiddenlinecube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face drawn where (x1 - x0)·(y0 - y2) - (y1 - y0)·(x0 - x2) > 0";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "hiddenlinecube.cpp: a wireframe cube turning, the edges of the faces turned away left out, in "
               "a colour picked at random.";
    }

private:
    void frame() override;

    glibc_random m_random;
    retro_model m_model = retro_model::load(retro_assets::cube4_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

hiddenlinecube::hiddenlinecube()
    : screen_effect(retro_320x240, frame_start::clear) {
    // RETRO_SetColor(1, RANDOM(256), RANDOM(256), RANDOM(256)): the program's compiler works its
    // arguments out last first, and a 256 is 0 as a byte
    const auto b = static_cast <std::uint8_t>(retro_below(m_random, 256));
    const auto g = static_cast <std::uint8_t>(retro_below(m_random, 256));
    const auto r = static_cast <std::uint8_t>(retro_below(m_random, 256));
    screen().set_palette_color(1, neutrino::color(r, g, b));
    m_model.c = 1;
}

void hiddenlinecube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_hidden_lines(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_hiddenlinecube() {
    return std::make_unique <hiddenlinecube>();
}

} // namespace demoscene
