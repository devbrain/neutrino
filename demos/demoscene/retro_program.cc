#include "retro_program.hh"

namespace demoscene {

retro_program::retro_program()
    : m_screen(neutrino::indexed_canvas::create({width, height})) {
    for (int i = 0; i < 256; ++i) {
        m_screen.set_palette_color(i, neutrino::color(0, 0, 0));
    }
}

void retro_program::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        m_screen.clear(0);
        frame();
    }
}

void retro_program::render(const neutrino::rect& viewport) {
    const int w = viewport.h * width / height;
    m_screen.present(neutrino::rect{viewport.x + (viewport.w - w) / 2, viewport.y, w, viewport.h});
}

} // namespace demoscene
