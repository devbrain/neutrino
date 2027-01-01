#include "copper_list.hh"

#include <algorithm>
#include <stdexcept>

namespace demoscene {

copper_list::copper_list(text_mode_canvas& screen, int entry, std::size_t lines, int entries)
    : m_screen(screen),
      m_entry(entry) {
    if (entries < 1 || entry < 0 || entry + entries > 256) {
        throw std::out_of_range("copper_list: entries outside the DAC's 256");
    }
    for (int k = 0; k < entries; ++k) {
        const dac_color held = to_dac_color(m_screen.get_palette_color(entry + k));
        m_entries.push_back({std::vector <dac_color>(lines), held, held});
    }
    m_screen.on_horizontal_retrace([this](text_mode_canvas& s, int scanline) {
        for (std::size_t k = 0; k < m_entries.size(); ++k) {
            const entry_lines& list = m_entries[k];
            const int index = m_entry + static_cast <int>(k);
            if (scanline == 0 || list.lines.empty()) {
                s.set_palette_color(index, list.first);
            } else {
                const std::size_t line = std::min(static_cast <std::size_t>(scanline - 1), list.lines.size() - 1);
                s.set_palette_color(index, list.lines[line]);
            }
        }
    });
}

copper_list::~copper_list() {
    m_screen.on_horizontal_retrace({});
}

std::span <dac_color> copper_list::lines(int k) {
    if (k < 0 || static_cast <std::size_t>(k) >= m_entries.size()) {
        throw std::out_of_range("copper_list: an entry past the list's");
    }
    return m_entries[static_cast <std::size_t>(k)].lines;
}

void copper_list::resize(std::size_t lines) {
    for (entry_lines& list : m_entries) {
        list.lines.resize(lines);
    }
}

void copper_list::finish_frame() noexcept {
    for (entry_lines& list : m_entries) {
        list.first = list.last;
        if (!list.lines.empty()) {
            list.last = list.lines.back();
        }
    }
}

} // namespace demoscene
