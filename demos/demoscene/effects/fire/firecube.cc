#include "fires.hh"
#include "../../retro_gfx.hh"
#include "../../retro_model.hh"
#include "../../retro_program.hh"

#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/// assets/cube4.obj of retro-demoeffects, the model the program loads.
constexpr std::string_view cube4_obj = R"(o assets/cube4.obj
v 1.000000 1.000000 1.000000
v 1.000000 1.000000 -1.000000
v 1.000000 -1.000000 1.000000
v 1.000000 -1.000000 -1.000000
v -1.000000 1.000000 1.000000
v -1.000000 1.000000 -1.000000
v -1.000000 -1.000000 1.000000
v -1.000000 -1.000000 -1.000000
vn 1.000000 1.000000 1.000000
vn 1.000000 1.000000 -1.000000
vn 1.000000 -1.000000 1.000000
vn 1.000000 -1.000000 -1.000000
vn -1.000000 1.000000 1.000000
vn -1.000000 1.000000 -1.000000
vn -1.000000 -1.000000 1.000000
vn -1.000000 -1.000000 -1.000000
f 5/1/1 1/1/1 2/1/1 6/1/1
f 2/1/1 1/1/1 3/1/1 4/1/1
f 6/1/1 2/1/1 4/1/1 8/1/1
f 5/1/1 6/1/1 8/1/1 7/1/1
f 1/1/1 5/1/1 7/1/1 3/1/1
f 4/1/1 3/1/1 7/1/1 8/1/1
)";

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
class firecube final : public retro_program {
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
    void frame(double deltatime) override;

    retro_model m_model = retro_model::load(cube4_obj);
    float m_ax = 0;
    float m_ay = 0;
    float m_az = 0;
};

firecube::firecube()
    : retro_program(before_frame::keep) {
    // Black to red, red to yellow, yellow to near white; the rest stays black
    for (int i = 0; i < 63; ++i) {
        set_color(i, static_cast <std::uint8_t>(i * 4), 0, 0);
    }
    for (int i = 63; i < 127; ++i) {
        set_color(i, 63 * 4, static_cast <std::uint8_t>((i - 63) * 4), 0);
    }
    for (int i = 127; i < 190; ++i) {
        set_color(i, 63 * 4, 63 * 4, static_cast <std::uint8_t>((i - 127) * 4));
    }
    m_model.c = 80;
    m_model.cintensity = 100;
}

void firecube::frame(double deltatime) {
    m_ax = static_cast <float>(m_ax + deltatime * 2);
    m_ay = static_cast <float>(m_ay + deltatime * 2);
    m_az = static_cast <float>(m_az + deltatime * 2);
    m_model.rotate(m_ax, m_ay, m_az);
    m_model.project();
    m_model.render_fire_wireframe(framebuffer(), random());
    retro_gfx::blur_8(framebuffer(), 3);
}

} // namespace

std::unique_ptr <effect_base> make_firecube() {
    return std::make_unique <firecube>();
}

} // namespace demoscene
