#include "offset_list.hh"

#include <algorithm>

namespace demoscene {

offset_list::offset_list(screen& s, std::size_t lines)
    : m_screen(s),
      m_lines(lines, s.width()) {
    m_screen.on_horizontal_retrace([this](screen& shown, int scanline) {
        if (!m_lines.empty()) {
            const std::size_t line = std::min(static_cast <std::size_t>(scanline), m_lines.size() - 1);
            shown.set_offset(m_lines[line]);
        }
    });
}

offset_list::~offset_list() {
    m_screen.on_horizontal_retrace({});
}

void offset_list::resize(std::size_t lines) {
    m_lines.resize(lines, m_screen.width());
}

} // namespace demoscene
