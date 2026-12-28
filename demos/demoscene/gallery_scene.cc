#include "gallery_scene.hh"

#include <format>
#include <string>
#include <string_view>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/window.hh>

#include "effects.hh"

namespace demoscene {

gallery_scene::gallery_scene() {
    switch_effect(0);
}

void gallery_scene::switch_effect(size_t index) {
    const auto effects = all();
    if (index >= effects.size() || (m_effect && index == m_active_index)) return;

    m_effect.reset(); // the one shown goes first: one effect at a time
    m_active_index = index;
    m_effect = effects[index]->make_effect();
}

void gallery_scene::next_effect() {
    switch_effect((m_active_index + 1) % all().size());
}

void gallery_scene::prev_effect() {
    switch_effect((m_active_index + all().size() - 1) % all().size());
}

void gallery_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    // Gallery navigation keys
    if (in.pressed(neutrino::key::tab) || in.pressed(neutrino::key::pagedown)) next_effect();
    if (in.pressed(neutrino::key::backspace) || in.pressed(neutrino::key::pageup)) prev_effect();
    if (in.pressed(neutrino::key::f1)) m_show_hud = !m_show_hud;

    // Direct jump keys
    if (in.pressed(neutrino::key::num_1)) switch_effect(0);
    if (in.pressed(neutrino::key::num_2)) switch_effect(1);
    if (in.pressed(neutrino::key::num_3)) switch_effect(2);
    if (in.pressed(neutrino::key::num_4)) switch_effect(3);
    if (in.pressed(neutrino::key::num_5)) switch_effect(4);
    if (in.pressed(neutrino::key::num_6)) switch_effect(5);
    if (in.pressed(neutrino::key::num_7)) switch_effect(6);
    if (in.pressed(neutrino::key::num_8)) switch_effect(7);
    if (in.pressed(neutrino::key::num_9)) switch_effect(8);
    if (in.pressed(neutrino::key::num_0)) switch_effect(9);
    if (in.pressed(neutrino::key::minus)) switch_effect(10);
    if (in.pressed(neutrino::key::equals)) switch_effect(11);
    if (in.pressed(neutrino::key::leftbracket)) switch_effect(12);
    if (in.pressed(neutrino::key::rightbracket)) switch_effect(13);
    if (in.pressed(neutrino::key::backslash)) switch_effect(14);
    if (in.pressed(neutrino::key::semicolon)) switch_effect(15);
    if (in.pressed(neutrino::key::apostrophe)) switch_effect(16);
    if (in.pressed(neutrino::key::comma)) switch_effect(17);
    if (in.pressed(neutrino::key::period)) switch_effect(18);
    if (in.pressed(neutrino::key::slash)) switch_effect(19);

    // Dispatch update to the effect shown
    if (m_effect) {
        m_effect->update(dt, in);
    }
}

void gallery_scene::render() {
    constexpr int target_width = 640;
    constexpr int target_height = 400; // Mode 13h doubled (320x200 -> 640x400)
    const neutrino::rect viewport{0, 0, target_width, target_height};

    // 1. Render the effect shown
    if (m_effect) {
        m_effect->render(viewport);
    }

    // 2. Render educational HUD overlay
    if (m_show_hud && m_effect) {
        render_hud(viewport);
    }
}

void gallery_scene::render_hud(const neutrino::rect& viewport) {
    const effect_info& info = *all()[m_active_index];
    // The effect's own text when it changes with what is shown, else its card's
    const std::string_view formula = m_effect->math_formula().empty() ? info.math_formula : m_effect->math_formula();
    const std::string_view description = m_effect->description().empty() ? info.description : m_effect->description();

    // Header Panel: Effect Title, Provenance & Description
    const neutrino::rect header_rect{10, 8, viewport.w - 20, 56};
    neutrino::draw_rect_fill(header_rect, neutrino::color{10, 15, 25, 210});
    neutrino::draw_rect(header_rect, neutrino::color{60, 90, 140, 255});

    const std::string title_line = std::format("[{}/{}] {}  ({})",
        info.number, all().size(), info.name, info.original_file);
    neutrino::draw_text(neutrino::point{header_rect.x + 8, header_rect.y + 8}, title_line, m_font,
                        {.color = neutrino::colors::yellow});

    const std::string author_line = std::format("Author: {} | Formula: {}",
        info.author, formula);
    neutrino::draw_text(neutrino::point{header_rect.x + 8, header_rect.y + 24}, author_line, m_font,
                        {.color = neutrino::color{140, 200, 255, 255}});

    neutrino::draw_text(neutrino::point{header_rect.x + 8, header_rect.y + 40}, description, m_font,
                        {.color = neutrino::color{200, 200, 200, 255}});

    // Footer Panel: Controls & Telemetry
    const neutrino::rect footer_rect{10, viewport.h - 44, viewport.w - 20, 36};
    neutrino::draw_rect_fill(footer_rect, neutrino::color{10, 15, 25, 210});
    neutrino::draw_rect(footer_rect, neutrino::color{60, 90, 140, 255});

    const std::string controls_line = std::format("Controls: {}", info.controls_hint);
    neutrino::draw_text(neutrino::point{footer_rect.x + 8, footer_rect.y + 6}, controls_line, m_font,
                        {.color = neutrino::color{230, 230, 230, 255}});

    const std::string nav_line = std::format("Tab/PgDn: Next | Bksp/PgUp: Prev (1..{}) | F1: Toggle HUD | FPS: {:.1f}",
        all().size(), neutrino::frame_rate());
    neutrino::draw_text(neutrino::point{footer_rect.x + 8, footer_rect.y + 20}, nav_line, m_font,
                        {.color = neutrino::color{120, 240, 160, 255}});
}

} // namespace demoscene
