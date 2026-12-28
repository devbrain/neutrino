#include "retro_program.hh"

#include <neutrino/video/with_blocks.hh>

#include <cstddef>
#include <cstring>

namespace demoscene {

retro_program::retro_program(before_frame before)
    : m_screen(neutrino::indexed_canvas::create({width, height})),
      m_before(before) {
    for (int i = 0; i < 256; ++i) {
        m_screen.set_palette_color(i, neutrino::color(0, 0, 0));
    }
}

void retro_program::set_color(int color, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    m_screen.set_palette_color(color, neutrino::color(r, g, b));
}

void retro_program::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        if (m_before == before_frame::clear) {
            m_framebuffer.fill(0);
        }
        frame(m_deltatime);
        m_deltatime = 1.0 / 60.0;
    }
}

void retro_program::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_screen, px) {
        for (int y = 0; y < height; ++y) {
            std::memcpy(px.row(y).data(), m_framebuffer.data() + static_cast <std::size_t>(y * width),
                        static_cast <std::size_t>(width));
        }
    }
    const int w = viewport.h * width / height;
    m_screen.present(neutrino::rect{viewport.x + (viewport.w - w) / 2, viewport.y, w, viewport.h});
}

} // namespace demoscene
