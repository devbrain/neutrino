#include "retrace_scroller.hh"

#include <algorithm>
#include <string_view>

namespace demoscene {

void retrace_scroller::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
    keys(in);
    for (int i = m_clock.advance(dt); i > 0; --i) {
        m_screen->vertical_retrace();
        retrace();
    }
}

void retrace_scroller::render(const neutrino::rect& viewport) {
    m_screen->present(viewport);
}

void retrace_scroller::keys(const neutrino::input_snapshot&) {}

text_mode_canvas& retrace_scroller::new_screen(text_mode mode) {
    m_screen = text_mode_canvas::create(mode);
    m_text = 0;
    return *m_screen;
}

void retrace_scroller::shift_left(int row, int cells) {
    text_cell* first = &m_screen->cell(0, row);
    std::copy(first + cells, first + text_mode_canvas::columns, first);
}

unsigned char retrace_scroller::next_char(std::string_view text) {
    const auto c = static_cast <unsigned char>(text[m_text]);
    m_text = (m_text + 1) % text.size();
    return c;
}

} // namespace demoscene
