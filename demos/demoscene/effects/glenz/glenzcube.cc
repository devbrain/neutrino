#include "glenzes.hh"
#include "../../retro_assets.hh"
#include "../../retro_model.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief glenzcube.cpp by Johan Gardhage (retro-demoeffects): a glenz solid -- every face drawn,
 *        each one's colour added to what is under it -- turning about three axes, in reds and
 *        whites where its faces cover each other.
 *
 * The RETRO model is a cube with a pyramid on each face, twenty-four triangles, half of them 1
 * and half 2 in a pattern of the program's, its colours 1 black, 2 dark red, 3 light red, 4 and
 * 5 white. Each frame it turns on by 2 radians a second about x, y and z, is projected at its
 * own size, and all its faces are added far to near to a screen cleared each frame, so a pixel
 * comes to the sum of the faces over it.
 */
class glenzcube final : public screen_effect {
public:
    glenzcube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "pixel += c(face), c = 1 or 2: the sum of the faces over each pixel";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "glenzcube.cpp: a cube with a pyramid on each face, its translucent faces adding up to reds "
               "and whites.";
    }

private:
    void frame() override;

    retro_model m_model = retro_model::load(retro_assets::glenz3_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

glenzcube::glenzcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    screen().set_palette_color(0, neutrino::color(0, 0, 0));
    screen().set_palette_color(1, neutrino::color(0, 0, 0));
    screen().set_palette_color(2, neutrino::color(40 * 4, 15 * 4, 15 * 4));      // dark red
    screen().set_palette_color(3, neutrino::color(60 * 4, 24 * 4, 24 * 4));      // light red
    screen().set_palette_color(4, neutrino::color(60 * 4, 60 * 4, 60 * 4));      // light white
    screen().set_palette_color(5, neutrino::color(63 * 4, 63 * 4, 63 * 4));      // dark white
    constexpr std::array <int, 24> c = {1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 2, 2, 1, 1, 2, 2};
    for (std::size_t i = 0; i < m_model.faces().size() && i < c.size(); ++i) {
        m_model.set_face_color(i, c[i]);
    }
}

void glenzcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project(1);
    m_model.render_glenz(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_glenzcube() {
    return std::make_unique <glenzcube>();
}

} // namespace demoscene
