#include "fires.hh"
#include "cube4_obj.hh"
#include "../../geometry/obj_model.hh"
#include "../../raster/fire_blur.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/screen_effect.hh"

#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A burning wireframe: a cube's edges drawn in random flame colours into a screen that a
 *        blur carries upwards and dims, and never clears.
 *
 * Each frame the cube turns on by 2 radians a second about x, y and z, is projected and has its
 * faces sorted far to near, and each face's edges are drawn with every pixel colour 80 plus a
 * random 0 to 100: orange to near white. Then each pixel becomes the mean of eight around it, the
 * two beside it and the three under it on each of the next two rows, less 3. Reading from below
 * carries the screen up, so the edges leave flames rising from yellow through red to black.
 *
 * Port notes: firecube.cpp by Johan Gardhage (retro-demoeffects). The blur leaves a mean of 1 to
 * 3 as it is, so the faintest reds stay on the screen.
 */
class burning_wireframe final : public screen_effect {
public:
    burning_wireframe();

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
    obj_model m_model = obj_model::load(assets::cube4_obj_data());
    radian_angles m_angles;
};

burning_wireframe::burning_wireframe()
    : screen_effect(window_320x240, frame_start::keep) {
    // Black to red, red to yellow, yellow to near white; the rest stays black
    for (int i = 0; i < 63; ++i) {
        screen().set_palette_color(i, dac_color(i, 0, 0));
    }
    for (int i = 63; i < 127; ++i) {
        screen().set_palette_color(i, dac_color(63, i - 63, 0));
    }
    for (int i = 127; i < 190; ++i) {
        screen().set_palette_color(i, dac_color(63, 63, i - 127));
    }
    m_model.base_color = 80;
    m_model.shade_count = 100;
}

void burning_wireframe::frame() {
    const double seconds = seconds_since_last_frame(time());
    m_angles.advance(seconds);
    m_model.rotate(m_angles);
    m_model.project(50, screen().centre());
    m_model.render_fire_wireframe(screen().pixels(), m_random);
    mean_blur(screen().pixels(), blur_8_taps, 3, blur_edges::clamp);
}

} // namespace

std::unique_ptr <effect_base> make_burning_wireframe() {
    return std::make_unique <burning_wireframe>();
}

} // namespace demoscene
