//
// Created by igor on 20/12/2026.
//

#pragma once

#include <neutrino/simplex/application.hh>

namespace sdlpp {
    class abstract_application;
}

namespace neutrino::simplex::detail {
    class application_adapter;

    /// @brief Reaches a simplex application's engine side: for the entry point and the tests.
    struct application_access {
        /// Makes the engine application that runs @p app, from its settings. Throws for
        /// settings that cannot start (no canvas size; a scaled window too big for an int, or
        /// one that truncates to nothing) and when it has already started; nothing of SDL
        /// starts here.
        static void launch(application& app);
        /// The engine application that runs @p app, once launched.
        [[nodiscard]] static application_adapter& adapter(application& app) noexcept;
        /// The SDL application SIMPLEX_MAIN's callbacks drive, once launched.
        [[nodiscard]] static sdlpp::abstract_application* runtime(application& app) noexcept;
    };
}
