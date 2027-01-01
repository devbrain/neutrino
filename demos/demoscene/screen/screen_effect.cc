#include "screen_effect.hh"

#include <source_location>
#include <type_traits>

namespace demoscene {

namespace {

[[nodiscard]] int per_second(const display& d) noexcept {
    return d.per_second;
}

[[nodiscard]] int per_second(text_mode) noexcept {
    return retrace_clock::vga_per_second;
}

} // namespace

template <typename Screen>
basic_screen_effect <Screen>::basic_screen_effect(display_type d, frame_start start, std::source_location made_in)
    : effect_base(made_in),
      m_display(d),
      m_screen(Screen::create(d)),
      m_clock(per_second(d)),
      m_start(start) {}

template <typename Screen>
void basic_screen_effect <Screen>::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    keys(in);
    for (int i = m_clock.advance(dt); i > 0; --i) {
        if constexpr (std::is_same_v <Screen, text_mode_canvas>) {
            m_screen.vertical_retrace();
        }
        if (m_start == frame_start::clear) {
            m_screen.clear();
        }
        frame();
        ++m_frames;
    }
}

template <typename Screen>
void basic_screen_effect <Screen>::render(const neutrino::rect& viewport) {
    m_screen.present(viewport);
}

template <typename Screen>
Screen& basic_screen_effect <Screen>::new_screen() {
    m_screen = Screen::create(m_display);
    return m_screen;
}

template <typename Screen>
void basic_screen_effect <Screen>::keys(const neutrino::input_snapshot&) {}

template class basic_screen_effect <screen>;
template class basic_screen_effect <text_mode_canvas>;

} // namespace demoscene
