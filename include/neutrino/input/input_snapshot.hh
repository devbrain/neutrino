//
// A frame-scoped snapshot of continuous input (pointer position, mouse buttons, keyboard
// scancodes, and gamepad states), sampled ONCE per frame by the application and handed to
// base_scene::fixed_update on the frame's fixed ticks, and to Simplex's on_update once per frame.
// A pure value type: no service lookup, directly constructible in a test so a scene's update
// can be driven with synthetic input (findings #12). Discrete, one-shot events still arrive
// through base_scene::handle_event.
//

#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <neutrino/input/keys.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/coordinates.hh>        // window_pos / render_pos
#include <neutrino/input/binding.hh>
#include <neutrino/input/hotkey.hh>
#include <neutrino/input/mouse_click.hh>
#include <neutrino/input/gamepad_button.hh>

namespace neutrino {
    class action;

    /// @brief The pointer position this frame, in BOTH window and render space. @c render is the one
    ///        update callbacks want: window input already mapped through to_render_coords() (so HiDPI scaling
    ///        and logical-presentation letterboxing are accounted for), so callbacks never re-derive it.
    struct pointer_state {
        window_pos window{}; ///< Window pixels, as SDL delivers mouse coordinates.
        render_pos render{}; ///< Render / logical-presentation space.
        /// @brief Is the pointer actually over this application's window?
        bool on_screen{false};
    };

    /// @brief Per-frame edge/held state for one button or key. @c pressed / @c released are true ONLY on the
    ///        transition frame; @c held is true whenever the button is down.
    struct button_state {
        bool pressed = false;
        bool released = false;
        bool held = false;

        [[nodiscard]] explicit operator bool() const noexcept {
            return held;
        }
    };

    /// @brief Frame-scoped input, sampled once per frame and passed to update callbacks by const reference.
    class NEUTRINO_EXPORT input_snapshot {
        public:
            static constexpr std::size_t max_scancodes = 512;
            static constexpr std::size_t max_gamepad_slots = 4;
            static constexpr std::size_t max_gamepad_buttons = static_cast<std::size_t>(pad_button::max);
            static constexpr std::size_t max_gamepad_axes = static_cast<std::size_t>(pad_axis::max);

            struct gamepad_slot_state {
                std::bitset<max_gamepad_buttons> pressed{};
                std::bitset<max_gamepad_buttons> released{};
                std::bitset<max_gamepad_buttons> held{};
                std::array<float, max_gamepad_axes> axes{};
                bool connected = false;
            };

            input_snapshot() = default;

            input_snapshot(pointer_state pointer,
                           button_state left, button_state middle, button_state right) noexcept;

            /// @brief A copy with every @c pressed / @c released edge cleared and wheel reset,
            /// but @c held, axes, and pointer intact -- what the 2nd..Nth substep of a frame receives.
            [[nodiscard]] input_snapshot without_edges() const noexcept;

            // --- Pointer & Mouse ---
            [[nodiscard]] const pointer_state& pointer() const noexcept { return m_pointer; }
            [[nodiscard]] button_state mouse(neutrino::mouse_button b) const noexcept;
            [[nodiscard]] int wheel() const noexcept { return m_wheel; }

            // Direct mouse conveniences: modifiers are ignored, as for keys; a mouse_click
            // matches them.
            [[nodiscard]] bool pressed(neutrino::mouse_button b) const noexcept { return mouse(b).pressed; }
            [[nodiscard]] bool held(neutrino::mouse_button b) const noexcept { return mouse(b).held; }
            [[nodiscard]] bool released(neutrino::mouse_button b) const noexcept { return mouse(b).released; }

            // --- Keyboard ---
            [[nodiscard]] button_state key(neutrino::key scan) const noexcept;
            [[nodiscard]] button_state key(neutrino::keycode code) const noexcept;
            [[nodiscard]] modifier modifiers() const noexcept { return m_modifiers; }

            // Direct keyboard conveniences: modifiers are ignored; a hotkey matches them.
            [[nodiscard]] bool pressed(neutrino::key scan) const noexcept { return key(scan).pressed; }
            [[nodiscard]] bool held(neutrino::key scan) const noexcept { return key(scan).held; }
            [[nodiscard]] bool released(neutrino::key scan) const noexcept { return key(scan).released; }

            // --- Gamepad ---
            [[nodiscard]] button_state gamepad_button_state(int slot, pad_button button) const noexcept;
            [[nodiscard]] float gamepad_axis(int slot, pad_axis axis) const noexcept;
            [[nodiscard]] bool gamepad_connected(int slot) const noexcept;
            [[nodiscard]] const gamepad_slot_state& gamepad(int slot) const noexcept;

            // --- Query Matcher Overloads ---
            [[nodiscard]] bool pressed(const hotkey& hk) const noexcept { return hk.pressed(*this); }
            [[nodiscard]] bool held(const hotkey& hk) const noexcept { return hk.held(*this); }
            [[nodiscard]] bool released(const hotkey& hk) const noexcept { return hk.released(*this); }

            [[nodiscard]] bool pressed(const mouse_click& mc) const noexcept { return mc.pressed(*this); }
            [[nodiscard]] bool held(const mouse_click& mc) const noexcept { return mc.held(*this); }
            [[nodiscard]] bool released(const mouse_click& mc) const noexcept { return mc.released(*this); }

            [[nodiscard]] bool pressed(const gamepad_button& gb) const noexcept { return gb.pressed(*this); }
            [[nodiscard]] bool held(const gamepad_button& gb) const noexcept { return gb.held(*this); }
            [[nodiscard]] bool released(const gamepad_button& gb) const noexcept { return gb.released(*this); }

            /// @brief The same as @c a.pressed(*this) etc. (action.hh).
            [[nodiscard]] bool pressed(const action& a) const;
            [[nodiscard]] bool held(const action& a) const;
            [[nodiscard]] bool released(const action& a) const;

            /**
             * @brief The binding that went down this frame, with the modifiers held, for a
             *        rebinding screen: Ctrl+S gives `mods::ctrl + key::s` (either side), S alone
             *        the plain `key::s`, a click `mouse_button::left` or `mods::ctrl +
             *        mouse_button::left`, a pad button `gamepad_button{slot, button}`.
             *
             * A modifier pressed alone is skipped, so the screen waits for the real key. Keys
             * come first (lowest scancode), then mouse buttons, then pads. Nothing if no binding
             * went down. Cancelling (Esc) is the screen's job.
             */
            [[nodiscard]] std::optional <binding> capture_binding() const;

            // --- Mutators (for application::sample_input and tests) ---
            void set_pointer(pointer_state ptr) noexcept { m_pointer = ptr; }
            void set_mouse(neutrino::mouse_button b, button_state s) noexcept;
            void set_wheel(int delta) noexcept { m_wheel = delta; }
            void set_key(neutrino::key scan, button_state s) noexcept;
            void set_modifiers(modifier mods) noexcept { m_modifiers = mods; }
            void set_gamepad_button(int slot, pad_button btn, button_state s) noexcept;
            void set_gamepad_axis(int slot, pad_axis axis, float val) noexcept;
            void set_gamepad_connected(int slot, bool connected) noexcept;

        private:
            pointer_state m_pointer{};
            button_state  m_left{};
            button_state  m_middle{};
            button_state  m_right{};
            button_state  m_x1{};
            button_state  m_x2{};
            int           m_wheel{0};

            std::bitset<max_scancodes> m_keys_pressed{};
            std::bitset<max_scancodes> m_keys_released{};
            std::bitset<max_scancodes> m_keys_held{};
            modifier m_modifiers{modifier::none};

            std::array<gamepad_slot_state, max_gamepad_slots> m_gamepads{};
    };
}
