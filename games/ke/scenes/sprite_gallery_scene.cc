//
// See sprite_gallery_scene.hh.
//

#include <ke/scenes/sprite_gallery_scene.hh>

#include <algorithm>
#include <cstddef>

#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/sprite.hh>

#include <ke/assets/sprites.hh>

namespace {
    using neutrino::point;

    // Layout in the (640x480) render space.
    constexpr int cell_w = 122;
    constexpr int cell_h = 52;
    constexpr int spr_x = 6;
    constexpr int spr_y = 4;
    constexpr int name_dy = 42; // name baseline offset within a cell
    constexpr int margin = 6;

    // The colour of the names.
    constexpr neutrino::color label_color{225, 225, 235, 255};
}

void sprite_gallery_scene::on_enter() {
    m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);

    // Made afresh on each entry; the instances and sprites go before the sheets they show.
    m_bonus.clear();
    m_enemy.clear();
    m_sprites.clear();
    // Each looping, as it does in the game.
    if (const auto it = m_res.tile_sheets.find("ke_spell"); it != m_res.tile_sheets.end()) {
        m_spell.emplace(rs::make_ke_sheet(it->second));
        for (int i = 0; i < 28; ++i) {
            const auto& made = m_sprites.emplace_back(rs::make_ke_sprite(
                *m_spell, rs::bonus_capsule(static_cast <rs::bonus>(i)), neutrino::sprite_loop::loop));
            m_bonus.emplace_back(made);
        }
    }
    if (const auto it = m_res.tile_sheets.find("ke_nmy"); it != m_res.tile_sheets.end()) {
        m_nmy.emplace(rs::make_ke_sheet(it->second));
        for (int i = 0; i < 8; ++i) {
            const auto& made = m_sprites.emplace_back(rs::make_ke_sprite(
                *m_nmy, rs::enemy_anim(static_cast <rs::enemy>(i)), neutrino::sprite_loop::loop));
            m_enemy.emplace_back(made);
        }
    }
    m_ready = true;
}

void sprite_gallery_scene::fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (neutrino::sprite_instance& s : m_bonus) {
        s.advance(dt);
    }
    for (neutrino::sprite_instance& s : m_enemy) {
        s.advance(dt);
    }
}

void sprite_gallery_scene::render() {
    if (!m_ready) {
        return;
    }
    const auto v = neutrino::render_size();
    const int cols = std::max(1, (v.width - margin) / cell_w);

    neutrino::draw_text(point{margin, 2}, "BONUSES", *m_font, {.color = label_color});
    const int b_top = 12;
    for (std::size_t i = 0; i < m_bonus.size(); ++i) {
        const int cx = margin + static_cast <int>(i) % cols * cell_w;
        const int cy = b_top + static_cast <int>(i) / cols * cell_h;
        neutrino::draw_sprite(point{cx + spr_x, cy + spr_y}, m_bonus[i]);
        neutrino::draw_text(point{cx, cy + name_dy}, rs::bonus_name(static_cast <rs::bonus>(i)), *m_font,
                           {.color = label_color});
    }

    const int b_rows = (static_cast <int>(m_bonus.size()) + cols - 1) / cols;
    const int e_top = b_top + b_rows * cell_h + 12;
    neutrino::draw_text(point{margin, e_top - 10}, "ENEMIES", *m_font, {.color = label_color});
    for (std::size_t i = 0; i < m_enemy.size(); ++i) {
        const int cx = margin + static_cast <int>(i) % cols * cell_w;
        const int cy = e_top + static_cast <int>(i) / cols * cell_h;
        neutrino::draw_sprite(point{cx + spr_x, cy + spr_y}, m_enemy[i]);
        neutrino::draw_text(point{cx, cy + name_dy}, rs::enemy_name(static_cast <rs::enemy>(i)), *m_font,
                           {.color = label_color});
    }
}
