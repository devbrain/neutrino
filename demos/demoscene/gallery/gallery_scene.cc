#include "gallery_scene.hh"

#include <format>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/text_layout.hh>
#include <neutrino/window.hh>

#include "effects.hh"
#include "DejaVuSansMono_ttf.hh"
#include <cstddef>
#include <optional>

namespace demoscene {

namespace {

constexpr float hud_font_size = 11.0f;
constexpr int panel_margin = 10;  // from the screen's edges
constexpr int panel_padding = 6;  // inside a panel
constexpr int text_gap = 2;       // between a panel's texts
constexpr neutrino::color panel_fill{10, 15, 25, 210};
constexpr neutrino::color panel_edge{60, 90, 140, 255};

struct hud_text {
    std::string text;
    neutrino::color color;
};

/// A panel across the screen holding @p texts one under the other, each wrapped to its width,
/// and as tall as they are: its top at @p y, or its bottom when @p from_bottom.
void draw_panel(const neutrino::rect& viewport, int y, bool from_bottom, std::span<const hud_text> texts,
                const neutrino::font& font) {
    const int width = viewport.w - 2 * panel_margin;
    const int text_width = width - 2 * panel_padding;
    std::vector<int> heights;
    int height = 2 * panel_padding;
    for (const hud_text& t : texts) {
        heights.push_back(neutrino::measure(t.text, font, {}, text_width).height);
        height += heights.back();
    }
    height += text_gap * (static_cast<int>(texts.size()) - 1);

    const neutrino::rect panel{viewport.x + panel_margin, from_bottom ? y - height : y, width, height};
    neutrino::draw_rect_fill(panel, panel_fill);
    neutrino::draw_rect(panel, panel_edge);
    int text_y = panel.y + panel_padding;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        neutrino::draw_text(neutrino::rect{panel.x + panel_padding, text_y, text_width, heights[i]}, texts[i].text,
                            font, {.color = texts[i].color});
        text_y += heights[i] + text_gap;
    }
}

} // namespace

neutrino::font make_hud_font() {
    // Whole Unicode blocks, so a formula may use any of their signs: Greek, the modifier
    // letters (a superscript T), super- and subscripts, letterlike symbols (a double-struck
    // C), arrows and mathematical operators. Latin-1 comes with every font.
    static const std::u32string extra = [] {
        std::u32string s;
        for (const auto& [first, last] : {std::pair{U'\u0370', U'\u03FF'}, std::pair{U'\u1D00', U'\u1D7F'},
                                          std::pair{U'\u2070', U'\u209F'}, std::pair{U'\u2100', U'\u214F'},
                                          std::pair{U'\u2190', U'\u21FF'}, std::pair{U'\u2200', U'\u22FF'}}) {
            for (char32_t c = first; c <= last; ++c) {
                s += c;
            }
        }
        return s;
    }();
    return neutrino::font::create(assets::DejaVuSansMono_ttf_data(), 0,
                                  {.pixel_size = hud_font_size, .extra_glyphs = extra});
}

gallery_scene::gallery_scene(std::size_t first, std::optional<std::size_t>& shown)
    : m_shown(shown) {
    switch_effect(first);
}

void gallery_scene::switch_effect(std::size_t index) {
    const auto effects = all();
    if (index >= effects.size() || (m_effect && index == m_active_index)) return;

    m_effect.reset(); // the one shown goes first: one effect at a time
    m_active_index = index;
    m_effect = effects[index]->make_effect();
    m_shown = index;
}

void gallery_scene::next_effect() {
    switch_effect((m_active_index + 1) % all().size());
}

void gallery_scene::prev_effect() {
    switch_effect((m_active_index + all().size() - 1) % all().size());
}

void gallery_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::escape)) {
        neutrino::pop_scene(); // back to the cards
        return;
    }
    if (in.pressed(neutrino::key::tab) || in.pressed(neutrino::key::pagedown)) next_effect();
    if (in.pressed(neutrino::key::backspace) || in.pressed(neutrino::key::pageup)) prev_effect();
    if (in.pressed(neutrino::key::f1)) m_show_hud = !m_show_hud;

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

    // Header: the effect's title, provenance, formula and description
    const hud_text header[] = {
        {std::format("[{}/{}] {}  ({})", info.number, all().size(), info.name, info.original_file),
         neutrino::colors::yellow},
        {std::format("Author: {}", info.author), neutrino::color{140, 200, 255, 255}},
        {std::format("Formula: {}", formula), neutrino::color{190, 225, 255, 255}},
        {std::string(description), neutrino::color{200, 200, 200, 255}},
    };
    draw_panel(viewport, viewport.y + 8, false, header, m_font);

    // Footer: the effect's keys and the gallery's
    const hud_text footer[] = {
        {std::format("Controls: {}", info.controls_hint), neutrino::color{230, 230, 230, 255}},
        {std::format("Tab/PgDn: Next | Bksp/PgUp: Previous | F1: HUD | Esc: Cards | FPS: {:.1f}",
                     neutrino::frame_rate()),
         neutrino::color{120, 240, 160, 255}},
    };
    draw_panel(viewport, viewport.y + viewport.h - 8, true, footer, m_font);
}

} // namespace demoscene
