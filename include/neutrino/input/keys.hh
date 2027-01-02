//
// Created by igor on 26/10/2026.
//

#pragma once

/**
 * @file keys.hh
 * @brief The engine's input-code vocabulary: keys, mouse buttons, gamepad buttons and axes.
 *
 * Engine-owned NAMES for sdlpp's input enums: aliases, not new types, so the
 * values pass to sdlpp unchanged. Client code writes @c neutrino::key::space and never names sdlpp.
 *
 * The gamepad enums are @ref neutrino::pad_button "pad_button" / @ref neutrino::pad_axis "pad_axis"
 * because @c gamepad_button is already the name of the per-slot button matcher (see
 * gamepad_button.hh) -- as @ref neutrino::key "key" feeds @c hotkey and
 * @ref neutrino::mouse_button "mouse_button" feeds @c mouse_click.
 */

#include <sdlpp/events/keyboard_codes.hh>
#include <sdlpp/events/mouse_codes.hh>
#include <sdlpp/input/gamepad.hh>

namespace neutrino {
    /// @brief A physical, layout-independent key (an SDL scancode): @c key::space, @c key::w, ...
    using key = sdlpp::scancode;               // sdlpp-ok
    /// @brief A layout-dependent virtual key code (an SDL keycode).
    using keycode = sdlpp::keycode;            // sdlpp-ok
    /// @brief A mouse button: @c mouse_button::left, @c mouse_button::middle,
    ///        @c mouse_button::right, ...
    using mouse_button = sdlpp::mouse_button;  // sdlpp-ok
    /// @brief A gamepad button: @c pad_button::south, @c pad_button::right_shoulder, ...
    using pad_button = sdlpp::gamepad_button;  // sdlpp-ok
    /// @brief A gamepad axis: @c pad_axis::leftx, @c pad_axis::right_trigger, ...
    using pad_axis = sdlpp::gamepad_axis;      // sdlpp-ok
}
