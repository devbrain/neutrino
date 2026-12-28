#include "retrace_scroller.hh"

#include <algorithm>

namespace demoscene {

namespace {
constexpr int retraces_per_second = 70;  // the VGA's text modes refresh at 70 Hz
constexpr double most_retraces_owed = 8.0;
}

void retrace_scroller::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        start();
    }
    keys(in);
    m_retraces_owed = std::min(m_retraces_owed + dt.count() * retraces_per_second, most_retraces_owed);
    while (m_retraces_owed >= 1.0) {
        m_screen->vertical_retrace();
        retrace();
        m_retraces_owed -= 1.0;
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
