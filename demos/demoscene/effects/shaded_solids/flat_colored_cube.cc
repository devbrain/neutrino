#include "solids.hh"
#include "cube4_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../screen/screen_effect.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Flat filling: each face of a turning cube filled in one colour of its own, the faces
 *        turned away left out.
 *
 * Each frame, on a cleared screen, the cube turns on by 2 radians a second about x, y and z and is
 * projected. A face looks at the viewer where its corners go round anticlockwise on the screen;
 * those faces are filled far to near, face i in colour 15 + i, six dark greens of the palette's
 * 32, each a little lighter than the one before.
 *
 * Port notes: flatcube.cpp by Johan Gardhage (retro-demoeffects).
 */
class flat_colored_cube final : public screen_effect {
public:
    flat_colored_cube();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "face i in colour 15 + i; colour k green 4 + 2.8·k";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "flatcube.cpp: a cube turning, each face filled in a flat green of its own, the faces turned "
               "away left out.";
    }

private:
    void frame() override;

    obj_model m_model = obj_model::load(assets::cube4_obj_data());
    radian_angles m_angles;
};

flat_colored_cube::flat_colored_cube()
    : screen_effect(window_320x240, frame_start::clear) {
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

void flat_colored_cube::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_flat(screen().pixels());
}

} // namespace

std::unique_ptr <effect_base> make_flat_colored_cube() {
    return std::make_unique <flat_colored_cube>();
}

} // namespace demoscene
