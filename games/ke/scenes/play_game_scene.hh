//
// Created by igor on 12/07/2026.
//

#pragma once

#include <optional>

#include <neutrino/neutrino.hh>

#include <ke/game/mechanics.hh>
#include <ke/assets/backdrop.hh>
#include <ke/assets/registry.hh>

// The KE gameplay scene: the level's backdrop on a layer drawn on demand, then the game's
// sprites (bricks, paddle, balls, enemies, capsules, sparks, the score) on a layer drawn every
// frame. Physics runs in game_mechanics.
//
// The assets are INJECTED, not looked up: they belong to the application, which owns them for
// the whole run and releases them in its teardown(). The scene previously called
// rs::clear_ke_assets() from on_exit -- unpublishing something it did not own -- so a second
// gameplay scene (a level transition, or a restart after game over) would hit the ENFORCE in
// require_ke_assets() the moment it entered. Taking the reference at construction makes the
// dependency visible and gives the scene nothing to clear.
class play_game_scene : public neutrino::base_scene {
    public:
        explicit play_game_scene(rs::ke_assets& assets)
            : m_assets(assets),
              // KE's 320x200 picture, stretched over the screen when combined. Drawn when the
              // level changes or the layer has lost what it held (its first frame, a device reset).
              m_backdrop(declare_layer({.size = neutrino::dim{rs::ke_screen_w, rs::ke_screen_h},
                                        .redraw = neutrino::redraw_mode::on_demand})),
              m_play(declare_layer()) {
        }

        void on_enter() override;
        void on_exit() override;
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
        void render() override;

    private:
        rs::ke_assets& m_assets;                             // owned by the application
        neutrino::layer_id m_backdrop;                       // the level's backdrop
        neutrino::layer_id m_play;                           // the sprites, over it
        std::optional <int> m_backdrop_level;                // the level m_backdrop shows
        game_mechanics m_mechanics;

        bool m_ready{false};
};
