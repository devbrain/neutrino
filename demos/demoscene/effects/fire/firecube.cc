#include "fires.hh"
#include "../../retro_assets.hh"
#include "../../retro_gfx.hh"
#include "../../retro_model.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief firecube.cpp by Johan Gardhage (retro-demoeffects): a burning wireframe cube, turning
 *        about three axes, on a screen blurred upwards and never cleared.
 *
 * Each frame the RETRO model turns on by 2 radians a second about x, y and z, is projected and
 * has its faces sorted far to near, and each face's edges are drawn as fire lines, every pixel
 * colour 80 plus a random 0 to 100: orange to near white. Then the library's 8-pixel blur,
 * decay 3, carries the screen up a row and dims it, so the edges leave flames rising from
 * yellow through red to black; the faintest reds, 1 to 3, which the decay leaves, stay.
 */
class firecube final : public screen_effect {
public:
    firecube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "edges 80 + RANDOM(100); c(x, y) ← mean(8 beside and below) - 3";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "firecube.cpp: a wireframe cube whose edges burn, each pixel a random flame, the flames rising "
               "through a blur on a screen never cleared.";
    }

private:
    void frame() override;

    glibc_random m_random;
    retro_model m_model = retro_model::load(retro_assets::cube4_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

firecube::firecube()
    : screen_effect(retro_320x240, frame_start::keep) {
    // Black to red, red to yellow, yellow to near white; the rest stays black
    for (int i = 0; i < 63; ++i) {
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>(i * 4), 0, 0));
    }
    for (int i = 63; i < 127; ++i) {
        screen().set_palette_color(i, neutrino::color(63 * 4, static_cast <std::uint8_t>((i - 63) * 4), 0));
    }
    for (int i = 127; i < 190; ++i) {
        screen().set_palette_color(i, neutrino::color(63 * 4, 63 * 4, static_cast <std::uint8_t>((i - 127) * 4)));
    }
    m_model.c = 80;
    m_model.cintensity = 100;
}

void firecube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_fire_wireframe(screen().pixels(), m_random);
    retro_gfx::blur_8(screen().pixels(), 3);
}

} // namespace

std::unique_ptr <effect_base> make_firecube() {
    return std::make_unique <firecube>();
}

} // namespace demoscene
