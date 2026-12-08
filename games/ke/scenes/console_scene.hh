//
// Created by igor on 08/12/2026.
//
// RM10's exit demo (painter.md RM10): a Quake-style console over the game.
//
// The ` key toggles it through a global_action, which fires before the scenes see the input,
// even while the console has the game paused, and takes the press out of their snapshot. The
// console scene is pinned only while the console is open. Its flags are fixed (R55):
// pauses_below, so the game below stops (on_pause, R29) and the console takes the keyboard.
// The panel slides down and back up on a layer of the scene's own, moved by its style's offset
// (R45), and shows a few lines of the game's state. Typing, a log backend and commands are
// follow-ups outside RM10.
//

#pragma once

#include <neutrino/neutrino.hh>

// What outlives the console scene: whether the console is open, and the toggle. Owned by the
// application while the game's assets are published.
class ke_console {
    public:
        ke_console();

        ke_console(const ke_console&) = delete;
        ke_console& operator=(const ke_console&) = delete;

        /// Where the panel heads: down when open, up when closed.
        [[nodiscard]] bool is_open() const noexcept { return m_open; }

        /// The scene, once slid up, asks to be unpinned.
        void scene_gone() noexcept { m_pinned = false; }
        [[nodiscard]] bool is_pinned() const noexcept { return m_pinned; }

    private:
        void toggle();

        bool m_open{false};
        bool m_pinned{false}; ///< the scene is pinned, or its pin request is on the way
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
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
        void render() override;

        /// 0: hidden above the screen, 1: all the way down.
        [[nodiscard]] float slide() const noexcept { return m_slide; }

    private:
        ke_console& m_console;
        neutrino::layer_id m_panel;
        float m_slide{0.0f};
};
