//
// Game-wide built render assets, published through a KE-local service accessor so
// define_sprites, the scenes, the model and the mechanics reach them without threading.
//

#pragma once

#include <optional>
#include <vector>

#include <neutrino/neutrino.hh>
#include <neutrino/video/text/font.hh>
#include <ke/assets/sprites.hh>
#include <ke/resources/resources.hh>
#include <ke/resources/cell.hh>

namespace rs {
    // Level-invariant render assets: the uploaded BOB sheets (actors + the backdrop's
    // walls/fill), each drawn at a frame index, and the sprites of the hit sparks and capsules.
    // Each sheet answers its own frame geometry (frame_rect), so no source sheet is retained.
    //
    // Owned by the APPLICATION for the whole run, populated by define_sprites(), published via
    // set_ke_assets and injected into the gameplay scene. Not scene-owned: a scene that cleared
    // them on exit would break the next scene that needs them (level transition, restart).
    // Released in application::teardown(), while the renderer is still alive. The sprites are
    // declared after the sheets their pictures lie in, so they go first. Non-copyable.
    struct ke_assets {
        std::optional<ke_sheet>     paddle;  ///< KE_RACK, the paddle forms
        std::optional<ke_sheet>     bricks;  ///< KE_BRICK
        std::optional<ke_sheet>     balls;   ///< KE_SPELL: balls, capsules, sparks
        std::optional<ke_sheet>     enemies; ///< KE_NMY, original BOB anchors
        std::optional<ke_sheet>     digits;  ///< KE_DIGIT score/lives
        std::optional<ke_sheet>     board;   ///< KE_BORD wall pillars (backdrop, top-left pivot)
        std::optional<ke_sheet>     fill;    ///< KE_FILL score/fill tiles (backdrop, top-left pivot)
        std::optional<neutrino::font> font;  ///< the BIOS 8x8 font (game over, the console), made with the assets

        std::vector<ke_level>       levels;

        std::optional<neutrino::sprite> hit_wall;  ///< sparks when the ball hits the wall (once)
        std::optional<neutrino::sprite> hit_brick; ///< sparks when the ball hits a brick (once)
        std::vector<neutrino::sprite> capsules;    ///< one looping capsule per bonus, 0..27

        game_resources*             m_resources{nullptr};

        ke_assets() = default;
        ke_assets(const ke_assets&) = delete;
        ke_assets& operator=(const ke_assets&) = delete;
    };

    // KE service accessor: the owner (the application) publishes a non-owning pointer; callers reach
    // the assets through it. Mirrors neutrino's service_locator pattern.
    void set_ke_assets(ke_assets& assets);
    [[nodiscard]] ke_assets& require_ke_assets();
    void clear_ke_assets();
}
