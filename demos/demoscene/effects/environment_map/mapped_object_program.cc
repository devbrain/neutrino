#include "mapped_object_program.hh"
#include "../../pictures/texture_maps.hh"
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

mapped_object_program::mapped_object_program(std::source_location made_in)
    : screen_effect(mode_13h, frame_start::keep, made_in),
      m_shades(span_shade_table()),
      m_environment(read_environment_128x256(assets::_128X256_RAW_data())),
      m_texture(read_texture_4096(assets::TEXTURE_002_data())),
      m_depth(screen_pixel_count) {
    restart();
}

fixed_matrix mapped_object_program::turn(int angle) {
    return turn_by_512ths(angle, (angle + angle) & (angles - 1), -angle);
}

void mapped_object_program::restart() {
    switch (m_number) {
        case 0:
            m_object = read_666_object(assets::BOINGTOR_666_data());
            break;
        case 1:
            m_object = fixed_point_cube();
            break;
        default: {
            const std::array <std::span <const std::uint8_t>, objects - 2> files{
                assets::CUBOID_666_data(), assets::FACE_666_data(), assets::TOR4_666_data(),
                assets::VDOPC_666_data(), assets::X_666_data(), assets::Y_666_data()};
            m_object = read_666_object(files.at(static_cast <std::size_t>(m_number - 2)));
            break;
        }
    }
    m_angle = 0;
    m_pass = 0;
}

void mapped_object_program::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::o)) {
        m_number = (m_number + 1) % objects;
        restart();
    }
}

void mapped_object_program::clear_depth() {
    std::ranges::fill(m_depth, std::int8_t{127});
}

void mapped_object_program::draw(std::span <std::uint8_t> page, const span_fill_params& params) {
    m_spans.draw(m_object, page, m_depth, {m_environment, m_texture, m_shades}, params);
}

void mapped_object_program::frame() {
    const std::span <std::uint8_t> page = screen().pixels();
    std::ranges::fill(page, std::uint8_t{0});
    clear_depth();
    m_angle = (m_angle + 1) % angles;
    pass(page, m_angle, m_pass);
    ++m_pass;
}

} // namespace demoscene
