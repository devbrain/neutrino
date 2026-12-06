//
// See sprite_gallery_scene.hh.
//

#include <ke/scenes/sprite_gallery_scene.hh>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>

#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/sprite.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/texture_atlas.hh>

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

    // Upload @p pixels whole, as one atlas picture, and register a sprite_sheet with one visual
    // per rect of @p frames inside it, recording the atlas + sheet in @p bundle for teardown.
    neutrino::sprite_sheet_id register_whole(neutrino::render_bundle& bundle, neutrino::image pixels,
                                             const std::vector <neutrino::rect>& frames) {
        neutrino::image_atlas atlas = neutrino::build_atlas(pixels);
        neutrino::sprite_sheet sheet(atlas.id());
        for (const auto& r : frames) {
            sheet.add_visual(neutrino::sprite_visual{.texture_rect = r});
        }
        bundle.atlases.push_back(neutrino::register_atlas(std::move(atlas)));
        const neutrino::sprite_sheet_id id = neutrino::register_sprite_sheet(std::move(sheet));
        bundle.sheets.push_back(id);
        return id;
    }

    // Register a decoded BOB sheet (surface + frame rects) as a sprite_sheet with one visual
    // per frame, recording the atlas + sheet in @p bundle for teardown.
    neutrino::sprite_sheet_id register_sheet(neutrino::render_bundle& bundle, const rs::tile_sheet_def& tsd) {
        auto dup = tsd.image.duplicate();
        ENFORCE(dup.has_value(), "failed to duplicate sheet surface");
        return register_whole(bundle, std::move(*dup), tsd.source_rects);
    }

    // Build a looping runtime state playing @p anim's block sequence from @p sheet.
    neutrino::sprite_state_id build_state(neutrino::render_bundle& bundle,
                                          neutrino::sprite_sheet_id sheet, const rs::ke_anim& anim) {
        const auto dur = std::chrono::duration_cast <neutrino::sprite_animation_duration>(anim.frame_duration());
        neutrino::sprite_animation animation(true);
        for (const std::uint8_t block : anim) {
            animation.add_frame(neutrino::make_sprite_animation_frame(
                neutrino::make_sprite_appearance(neutrino::visual_ref(sheet, block)), dur));
        }
        const neutrino::sprite_animation_id aid = neutrino::register_sprite_animation(std::move(animation));
        bundle.animations.push_back(aid);
        const neutrino::sprite_state_id state = neutrino::create_sprite_state(aid);
        bundle.states.push_back(state);
        return state;
    }

    // The colour of the names.
    constexpr neutrino::color label_color{225, 225, 235, 255};
}

sprite_gallery_scene::~sprite_gallery_scene() {
    neutrino::unregister_font(m_font);
}

void sprite_gallery_scene::on_enter() {
    m_font = neutrino::register_font(neutrino::bios_font::cga_8x8, neutrino::atlas_texture_format::automatic,
                                     neutrino::texture_filter::nearest);

    if (const auto it = m_res.tile_sheets.find("ke_spell"); it != m_res.tile_sheets.end()) {
        const neutrino::sprite_sheet_id spell = register_sheet(m_bundle, it->second);
        for (int i = 0; i < 28; ++i) {
            m_bonus.push_back(build_state(m_bundle, spell, rs::bonus_capsule(static_cast <rs::bonus>(i))));
        }
    }
    if (const auto it = m_res.tile_sheets.find("ke_nmy"); it != m_res.tile_sheets.end()) {
        const neutrino::sprite_sheet_id nmy = register_sheet(m_bundle, it->second);
        for (int i = 0; i < 8; ++i) {
            m_enemy.push_back(build_state(m_bundle, nmy, rs::enemy_anim(static_cast <rs::enemy>(i))));
        }
    }
    m_ready = true;
}

void sprite_gallery_scene::fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) {
    // States advance from the application update loop; nothing to do here.
}

void sprite_gallery_scene::render() {
    if (!m_ready) {
        return;
    }
    const auto v = neutrino::render_size();
    const int cols = std::max(1, (v.width - margin) / cell_w);

    neutrino::draw_text(point{margin, 2}, "BONUSES", m_font, {.color = label_color});
    const int b_top = 12;
    for (std::size_t i = 0; i < m_bonus.size(); ++i) {
        const int cx = margin + static_cast <int>(i) % cols * cell_w;
        const int cy = b_top + static_cast <int>(i) / cols * cell_h;
        neutrino::draw_sprite(point{cx + spr_x, cy + spr_y}, m_bonus[i]);
        neutrino::draw_text(point{cx, cy + name_dy}, rs::bonus_name(static_cast <rs::bonus>(i)), m_font,
                           {.color = label_color});
    }

    const int b_rows = (static_cast <int>(m_bonus.size()) + cols - 1) / cols;
    const int e_top = b_top + b_rows * cell_h + 12;
    neutrino::draw_text(point{margin, e_top - 10}, "ENEMIES", m_font, {.color = label_color});
    for (std::size_t i = 0; i < m_enemy.size(); ++i) {
        const int cx = margin + static_cast <int>(i) % cols * cell_w;
        const int cy = e_top + static_cast <int>(i) / cols * cell_h;
        neutrino::draw_sprite(point{cx + spr_x, cy + spr_y}, m_enemy[i]);
        neutrino::draw_text(point{cx, cy + name_dy}, rs::enemy_name(static_cast <rs::enemy>(i)), m_font,
                           {.color = label_color});
    }
}
