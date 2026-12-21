//
// Created by igor on 08/12/2026.
//

#include <ke/scenes/console_scene.hh>

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <string>

#include <ke/assets/backdrop.hh>
#include <ke/assets/registry.hh>
#include <ke/game/model.hh>

ke_console::ke_console()
    : m_toggle("Console", {neutrino::key::grave}, [this] { toggle(); }) {
}

void ke_console::toggle() {
    m_open = !m_open;
    // Closing: the scene slides up, then unpins itself. Opening while it is still sliding up
    // turns it back down: it still shows the console.
    if (m_open && m_scene == nullptr) {
        auto scene = std::make_unique <console_scene>(*this);
        m_scene = scene.get();
        neutrino::pin_scene(std::move(scene));
    }
}

console_scene::console_scene(ke_console& console)
    : m_console(console),
      m_panel(declare_layer()) {
}

void console_scene::on_exit() {
    m_console.scene_gone(this); // whichever way it left the slot
}

void console_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    const float step = dt.count() / slide_seconds;
    m_slide = m_console.is_open() ? std::min(1.0f, m_slide + step) : std::max(0.0f, m_slide - step);
    if (m_slide == 0.0f && !m_console.is_open() && m_console.shown_by(this)) {
        m_console.scene_gone(this);
        neutrino::unpin_scene(); // slid up: gone
    }
}

void console_scene::render() {
    // Whole pixels: the panel steps down a row at a time, as pixel art does.
    style_of(m_panel).offset = neutrino::render_delta{0.0f, std::trunc((m_slide - 1.0f) * panel_height)};
    const neutrino::font_id font = rs::require_ke_assets().font.value();
    const model& m = model::instance();
    const std::string status = std::format("LEVEL {}  SCORE {:06}  LIVES {}", m.get_level() + 1, m.get_score(),
                                           std::max(0, m.get_lives()));
    WITH_LAYER(m_panel) {
        neutrino::draw_rect_fill(neutrino::rect{0, 0, rs::ke_screen_w, panel_height},
                                 neutrino::color{0, 0, 0, 200});
        neutrino::draw_rect_fill(neutrino::rect{0, panel_height - 1, rs::ke_screen_w, 1},
                                 neutrino::color{255, 235, 120, 255});
        const neutrino::text_params title{.color = {255, 235, 120, 255}};
        neutrino::draw_text(neutrino::point{4, 4}, "KRYPTON EGG CONSOLE", font, title);
        neutrino::draw_text(neutrino::point{4, 20}, status, font);
        neutrino::draw_text(neutrino::point{4, 32}, "THE GAME IS PAUSED. ` CLOSES.", font);
    }
}
