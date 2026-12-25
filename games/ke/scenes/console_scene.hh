//
// Created by igor on 08/12/2026.
//
// A Quake-style console over the game, a pinned scene.
//
// The ` key toggles it through a global_action, which fires before the scenes see the input,
// even while the console has the game paused, and takes the press out of their snapshot. The
// console scene is pinned only while the console is open. Its flags are fixed, as a scene's
// flags are while it is on the stack: pauses_below, so the game below stops (on_pause) and the
// console takes the keyboard. The panel slides down and back up on a layer of the scene's own,
// moved by its style's offset, and shows a few lines of the game's state. Typing, a log backend
// and commands are not done yet.
//

#pragma once

#include <neutrino/neutrino.hh>

class console_scene;

// What outlives the console scene: whether the console is open, which scene shows it, and the
// toggle. Owned by the application while the game's assets are published.
class ke_console {
    public:
        ke_console();

        ke_console(const ke_console&) = delete;
        ke_console& operator=(const ke_console&) = delete;

        /// Where the panel heads: down when open, up when closed.
        [[nodiscard]] bool is_open() const noexcept { return m_open; }

        /// Does @p scene show the console? Pinned, or its pin request on the way.
        [[nodiscard]] bool shown_by(const console_scene* scene) const noexcept { return m_scene == scene; }

        /// @p scene no longer shows the console: it has slid up and asked to be unpinned, or it
        /// left the slot some other way (another scene pinned in its place). The console is
        /// closed then. A scene that no longer shows it changes nothing: one that slid up and
        /// left after ` had pinned the next.
        void scene_gone(const console_scene* scene) noexcept {
            if (m_scene == scene) {
                m_scene = nullptr;
                m_open = false;
            }
        }

    private:
        void toggle();

        bool m_open{false};
        const console_scene* m_scene{nullptr}; ///< the scene showing the console; compared only
        neutrino::global_action m_toggle;
};

class console_scene : public neutrino::base_scene {
    public:
        static constexpr int panel_height = 48;      ///< six 8x8 text lines
        static constexpr float slide_seconds = 0.25f; ///< all the way down, or up

        explicit console_scene(ke_console& console);

        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::pauses_below;
        }
        void on_exit() override;
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
        void render() override;

        /// 0: hidden above the screen, 1: all the way down.
        [[nodiscard]] float slide() const noexcept { return m_slide; }

    private:
        ke_console& m_console;
        neutrino::layer_id m_panel;
        float m_slide{0.0f};
};
