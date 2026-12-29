#include "retro_program.hh"

#include <neutrino/video/with_blocks.hh>

#include <cstddef>
#include <cstring>
#include <cstdint>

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
    // 4:3 in the middle, as large as the viewport holds: bars at the sides of a wider viewport,
    // above and below a narrower one
    neutrino::rect at = viewport;
    if (viewport.w * height >= viewport.h * width) {
        at.w = viewport.h * width / height;
        at.x += (viewport.w - at.w) / 2;
    } else {
        at.h = viewport.w * height / width;
        at.y += (viewport.h - at.h) / 2;
    }
    m_screen.present(at);
}

} // namespace demoscene
