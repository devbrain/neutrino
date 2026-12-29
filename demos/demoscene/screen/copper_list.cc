#include "copper_list.hh"

#include <algorithm>

namespace demoscene {

copper_list::copper_list(text_mode_canvas& screen, int entry, std::size_t lines)
    : m_screen(screen),
      m_lines(lines) {
    m_screen.on_horizontal_retrace([this, entry](text_mode_canvas& s, int scanline) {
        if (scanline == 0 || m_lines.empty()) {
            s.set_palette_color(entry, m_first);
        } else {
            const std::size_t line = std::min(static_cast <std::size_t>(scanline - 1), m_lines.size() - 1);
            s.set_palette_color(entry, m_lines[line]);
        }
    });
}

copper_list::~copper_list() {
    m_screen.on_horizontal_retrace({});
}

void copper_list::resize(std::size_t lines) {
    m_lines.resize(lines);
}

void copper_list::finish_frame() noexcept {
    m_first = m_last;
    if (!m_lines.empty()) {
        m_last = m_lines.back();
    }
}

} // namespace demoscene
