//
// Created by igor on 12/07/2026.
//
// The Krypton Egg application: loads the game's resource archive, ke.rsc, from its data folder
// (the folder in argv[1], or the default one) and runs the gameplay scene.
// NEUTRINO_MAIN(krypton_egg) is in main.cc, so tests can drive the application through its SDL
// callbacks.
//

#pragma once

#include <memory>

#include <neutrino/application.hh>

#include <ke/assets/registry.hh>
#include <ke/resources/resources.hh>
#include <ke/scenes/console_scene.hh>

class krypton_egg : public neutrino::application {
    public:
        /// The data folder read when the command line names none (`ke <data folder>`); ke.rsc is
        /// found in it whatever its case.
        static constexpr const char* default_data_folder = "/home/igor/games/ke/Krypton-Egg_DOS_EN";

        krypton_egg();

    protected:
        // The gameplay scene, over the assets ready() built; none when ready() bailed out. Swap
        // in sprite_gallery_scene (built from m_res) to see the sprites.
        std::unique_ptr <neutrino::base_scene> create_initial_scene() override;

        void ready() override;

        // The counterpart to ready(): release the assets HERE, not by letting the member die in
        // ~krypton_egg(). ke_assets owns atlases holding GPU textures, and ~krypton_egg() runs after the
        // base class has already taken the renderer down -- releasing them there frees texture
        // handles against a dead device. This hook runs while the renderer is still alive.
        void teardown() override;

    private:
        static neutrino::application_config make_config();

        rs::game_resources m_res;
        // Owned here for the whole run, published via set_ke_assets and injected into the
        // gameplay scene. Indirect so teardown() can release it at the right moment -- ke_assets
        // is non-copyable/non-movable (it is published by address), so a by-value member could
        // only be destroyed with the application itself, which is too late.
        std::unique_ptr <rs::ke_assets> m_assets;
        // The console (` toggles it): made once the assets are published, which
        // its scene draws with, and released before them.
        std::unique_ptr <ke_console> m_console;
};
