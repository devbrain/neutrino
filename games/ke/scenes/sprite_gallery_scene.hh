//
// Debug scene: draws every bonus capsule (KE_SPELL) and enemy (KE_NMY) as an animated
// sprite with its name below, in the BIOS 8x8 font.
//

#pragma once

#include <optional>
#include <vector>

#include <neutrino/neutrino.hh>
#include <neutrino/video/text/font.hh>
#include <ke/assets/sprites.hh>
#include <ke/resources/resources.hh>
#include <ke/format/archive.hh>

class sprite_gallery_scene : public neutrino::base_scene {
    public:
        explicit sprite_gallery_scene(const rs::game_resources& res) : m_res(res) {}

        void on_enter() override;
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
        void render() override;

    private:
        const rs::game_resources& m_res;
        // The uploaded sheets, declared before the sprites over their pictures, so they go
        // after them.
        std::optional <rs::ke_sheet> m_spell;
        std::optional <rs::ke_sheet> m_nmy;
        std::vector <neutrino::sprite> m_sprites;           // the bonuses', then the enemies'
        std::optional <neutrino::font> m_font;              // made in on_enter()
        std::vector <neutrino::sprite_instance> m_bonus;    // one per bonus (0..27)
        std::vector <neutrino::sprite_instance> m_enemy;    // one per enemy (0..7)
        bool m_ready = false;
};
