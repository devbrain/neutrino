#include "mode13h_program.hh"

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <cstddef>
#include <cstring>

namespace demoscene {

mode13h_program::mode13h_program(before_frame before)
    : m_canvas(neutrino::indexed_canvas::create(screen_size)),
      m_before(before) {
    m_canvas.set_palette(neutrino::vga_palette());
}

void mode13h_program::set_dac(int index, int r, int g, int b) {
    const auto port = [](int byte) { return static_cast <std::uint8_t>(byte & 0x3f); };
    m_canvas.set_palette_color(index, neutrino::from_vga6(port(r), port(g), port(b)));
}

void mode13h_program::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        if (m_before == before_frame::clear) {
            m_virscr.fill(0);
        }
        frame();
    }
}

void mode13h_program::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < screen_height; ++y) {
            std::memcpy(px.row(y).data(), m_virscr.data() + static_cast <std::size_t>(y) * screen_width,
                        screen_width);
        }
    }
    m_canvas.present(viewport);
}

} // namespace demoscene
