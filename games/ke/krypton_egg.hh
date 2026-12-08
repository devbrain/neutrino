//
// Created by igor on 12/07/2026.
//
// The Krypton Egg application: loads the game's resource archive (the path in argv[1], or the
// default one) and runs the gameplay scene. NEUTRINO_MAIN(krypton_egg) is in main.cc, so tests
// can drive the application through its SDL callbacks.
//

#pragma once

#include <memory>
#include <string>

#include <neutrino/application.hh>

#include <ke/assets/registry.hh>
#include <ke/resources/resources.hh>
#include <ke/scenes/console_scene.hh>

class krypton_egg : public neutrino::application {
    public:
        /// The resource archive read when argv[1] names none.
        static constexpr const char* default_archive = "/home/igor/games/ke/Krypton-Egg_DOS_EN/ke.rsc";

        krypton_egg();

    protected:
        // Default to the sprite gallery (built from m_res, loaded in ready()). Swap for
        // play_game_scene to run the game.
        std::unique_ptr <neutrino::base_scene> create_initial_scene() override;

        void on_config(int argc, char* argv[]) override;

        void ready() override;

        // The counterpart to ready(): release the assets HERE, not by letting the member die in
        // ~krypton_egg(). ke_assets owns a sprite_cache holding GPU textures, and ~krypton_egg() runs after the
        // base class has already taken the renderer down -- releasing them there frees texture
        // handles against a dead device. This hook runs while the renderer is still alive.
        void teardown() override;

    private:
        static neutrino::application_config make_config();

        std::string m_path_to_rs;
        rs::game_resources m_res;
        // Owned here for the whole run, published via set_ke_assets and injected into the
        // gameplay scene. Indirect so teardown() can release it at the right moment -- ke_assets
        // is non-copyable/non-movable (it holds a live sprite_cache), so a by-value member could
        // only be destroyed with the application itself, which is too late.
        std::unique_ptr <rs::ke_assets> m_assets;
        // The console (` toggles it, RM10's exit demo): made once the assets are published, which
        // its scene draws with, and released before them.
        std::unique_ptr <ke_console> m_console;
};
