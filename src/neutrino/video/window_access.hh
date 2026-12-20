//
// Created by igor on 20/12/2026.
//

#pragma once

#include <sdlpp/video/window.hh>

namespace neutrino {
    /// @brief The active application's window. Internal (RM12): a game changes the window
    ///        through window.hh and never holds it. For the engine and its tests.
    [[nodiscard]] sdlpp::window& get_window();
}
