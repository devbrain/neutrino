#include "vollmer_program.hh"
#include "../../pictures/vollmer_maps.hh"
#include "../../screen/display.hh"

#include "BOINGTOR_666.hh"
#include "CUBOID_666.hh"
#include "FACE_666.hh"
#include "TEXTURE_002.hh"
#include "TOR4_666.hh"
#include "VDOPC_666.hh"
#include "X_666.hh"
#include "Y_666.hh"
#include "_128X256_RAW.hh"

#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <source_location>

namespace demoscene {

namespace {

constexpr int objects = 8;                  // BOINGTOR, the cube and the other six .666 files

} // namespace

vollmer_program::vollmer_program(std::source_location made_in)
    : screen_effect(mode_13h, frame_start::keep, made_in),
      m_shades(vollmer_shades()),
      m_environment(read_vollmer_environment(assets::_128X256_RAW_data())),
      m_texture(read_vollmer_texture(assets::TEXTURE_002_data())),
      m_depth(screen_pixel_count) {
    restart();
}

fixed_matrix vollmer_program::turn(int angle) {
    return vollmer_turn(angle, (angle + angle) & (angles - 1), -angle);
}

void vollmer_program::restart() {
    switch (m_number) {
        case 0:
            m_object = read_vollmer_object(assets::BOINGTOR_666_data());
            break;
        case 1:
            m_object = vollmer_cube();
            break;
        default: {
            const std::array <std::span <const std::uint8_t>, objects - 2> files{
                assets::CUBOID_666_data(), assets::FACE_666_data(), assets::TOR4_666_data(),
                assets::VDOPC_666_data(), assets::X_666_data(), assets::Y_666_data()};
            m_object = read_vollmer_object(files.at(static_cast <std::size_t>(m_number - 2)));
            break;
        }
    }
    m_angle = 0;
    m_pass = 0;
}

void vollmer_program::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::o)) {
        m_number = (m_number + 1) % objects;
        restart();
    }
}

void vollmer_program::clear_depth() {
    std::ranges::fill(m_depth, std::int8_t{127});
}

void vollmer_program::draw(std::span <std::uint8_t> page, const vollmer_draw_params& params) {
    m_spans.draw(m_object, page, m_depth, {m_environment, m_texture, m_shades}, params);
}

void vollmer_program::frame() {
    const std::span <std::uint8_t> page = screen().pixels();
    std::ranges::fill(page, std::uint8_t{0});
    clear_depth();
    m_angle = (m_angle + 1) % angles;
    pass(page, m_angle, m_pass);
    ++m_pass;
}

} // namespace demoscene
