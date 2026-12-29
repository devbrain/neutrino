#include "solids.hh"
#include "../../retro_assets.hh"
#include "../../retro_model.hh"
#include "../../screen/screen_effect.hh"
#include "../../runtime/glibc_random.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief phongcube.cpp by Johan Gardhage (retro-demoeffects): a cube turning about three axes,
 *        each pixel of the faces towards the viewer shaded by the light on it, with a highlight.
 *
 * Each frame the RETRO model -- the cube of twelve triangles, a normal at each corner pointing
 * out from the middle -- turns on by 2 radians a second about x, y and z and is projected, and
 * the faces facing the viewer are filled far to near on a screen cleared each frame. The
 * corners' normals are blended along the edges and across each row, and each pixel's colour is
 * 63 times the cosine between its normal and the light, which comes from the viewer, held to 0
 * to 62. The program makes its 64 colours at random: a diffuse part that grows with the cosine
 * and a highlight that grows with its 12th power, so the cube shines where it faces the viewer.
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

    retro_model m_model = retro_model::load(retro_assets::cube_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

phongcube::phongcube()
    : screen_effect(retro_320x240, frame_start::clear) {
    set_random_phong_palette();
    m_model.c = 0;
    m_model.cintensity = 63 - m_model.c;
    m_model.set_light_source(0, 0, -1);
}

/// RETRO_CreateRandomPhongPalette's 64 colours and exponent 12, set as RETRO_Set6bitPalette
/// sets them. The library seeds the random numbers with the time first; a port starts from the
/// seed a program starts from. The program sets the other 192 entries from memory it never
/// wrote; the cube draws none of them, and they stay black.
void phongcube::set_random_phong_palette() {
    glibc_random seeded;
    const auto next = [&seeded](int n) { return static_cast <float>(seeded.rand() % n); };
    const float rdiff = next(20);
    const float rspec = next(50);
    const float gdiff = next(20);
    const float gspec = next(50);
    const float bdiff = next(20);
    const float bspec = next(50);
    float angle = static_cast <float>(std::numbers::pi / 2);
    const auto angledelta = static_cast <float>(std::numbers::pi / 2 / 64);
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
        // 6 bits a component
        screen().set_palette_color(i, neutrino::color(static_cast <std::uint8_t>((r & 63) << 2),
                                                      static_cast <std::uint8_t>((g & 63) << 2),
                                                      static_cast <std::uint8_t>((b & 63) << 2)));
        angle -= angledelta;
    }
}

void phongcube::frame() {
    const double deltatime = retro_deltatime(time());
    m_ax = static_cast <float>(static_cast <double>(m_ax) + deltatime * 2);
    m_ay = static_cast <float>(static_cast <double>(m_ay) + deltatime * 2);
    m_az = static_cast <float>(static_cast <double>(m_az) + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_phong(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_phongcube() {
    return std::make_unique <phongcube>();
}

} // namespace demoscene
