#include "canvas_effect.hh"

namespace demoscene {

void canvas_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float delta = dt.count();
    m_time += delta;
    step(delta, in);
}

void canvas_effect::render(const neutrino::rect& viewport) {
    draw();
    m_canvas.present(viewport);
}

} // namespace demoscene
