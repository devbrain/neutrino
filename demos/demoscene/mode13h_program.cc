#include "mode13h_program.hh"

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <cstdint>

namespace demoscene {

mode13h_program::mode13h_program(before_frame before)
    : m_canvas(neutrino::indexed_canvas::create(screen_size)),   // the BIOS's palette for the mode
      m_before(before) {}

void mode13h_program::set_dac(int index, int r, int g, int b) {
    const auto port = [](int byte) { return static_cast <std::uint8_t>(byte & 0x3f); };
    m_canvas.set_palette_color(index, neutrino::from_vga6(port(r), port(g), port(b)));
}

void mode13h_program::set_max_scan_line(int value) {
    if (value < 0 || value > 31 || value % 2 == 0) {
        throw std::invalid_argument("set_max_scan_line: not an odd value from 1 to 31");
    }
    m_row_scans = value + 1;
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
        // a canvas row is two of the 400 scanlines
        for (int y = 0; y < screen_height; ++y) {
            const auto row = static_cast <std::size_t>(2 * y / m_row_scans);
            std::memcpy(px.row(y).data(), m_virscr.data() + row * screen_width, screen_width);
        }
    }
    m_canvas.present(viewport);
}

} // namespace demoscene
