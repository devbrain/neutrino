//
// Debug scene: draws every bonus capsule (KE_SPELL) and enemy (KE_NMY) as an animated
// sprite with its name below, in the BIOS 8x8 font.
//

#pragma once

#include <optional>
#include <vector>

#include <neutrino/neutrino.hh>
#include <neutrino/video/text/font.hh>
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
        // The uploaded sheets. Declared before m_bundle, so they go after the sprite sheets
        // over them.
        std::vector <neutrino::atlas> m_atlases;
        // Owns the sprite resources this scene registers (sheets, animations, states) and
        // tears them down in dependency order when the scene is destroyed.
        neutrino::render_bundle m_bundle;
        std::optional <neutrino::font> m_font; // made in on_enter()
        std::vector <neutrino::sprite_state_id> m_bonus; // one per bonus (0..27)
        std::vector <neutrino::sprite_state_id> m_enemy; // one per enemy (0..7)
        bool m_ready = false;
};
