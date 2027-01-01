#include "canvas_effect.hh"

namespace demoscene {

void canvas_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float delta = dt.count();
    m_time += static_cast <double>(delta);
    step(delta, in);
    if (m_frames) {
        for (int n = m_frames->advance(dt); n > 0; --n) {
            frame();
        }
    }
}

void canvas_effect::render(const neutrino::rect& viewport) {
    draw();
    m_canvas.present(viewport);
}

} // namespace demoscene
