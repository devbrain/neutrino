//
// The tutorials the launcher shows: each one's card, the scene the card opens, and how a
// tutorial puts its card there.
//

#pragma once

#include <neutrino/scene/base_scene.hh>

#include <memory>
#include <string_view>

namespace tutorials {
    /// @brief A tutorial as the launcher shows it: its card, and the scene the card opens.
    ///
    /// The scene is pushed over the cards and pops itself on Escape, which goes back to them.
    struct tutorial {
        int part;                  ///< Its part in its series: "Part 6" on the card, and `neutrino_tutorials 6`.
        std::string_view title;    ///< Its title, as its page's, without "Part N:".
        std::string_view summary;  ///< One line under the title.
        std::unique_ptr <neutrino::base_scene> (*make_scene)(); ///< Makes its scene.
    };

    /// @brief Puts a tutorial among the launcher's cards. A tutorial's file
    ///        (tutorials/drawing/06_layers.cc) ends with one, in its anonymous namespace:
    ///
    /// @code
    /// const tutorials::registration card{{
    ///     .part = 6,
    ///     .title = "Layers",
    ///     .summary = "A night lake in three layers, each redrawn when it must",
    ///     .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <layers_scene>(); }}};
    /// @endcode
    ///
    /// The launcher shows the cards in the order of their parts (all()); two tutorials with one
    /// part number stop it at start, with an error that names them. The tutorials are sources of
    /// the launcher's object library, so each registration reaches the programs that link it.
    class registration {
        public:
            /// Registers @p t; it stays registered while the program runs.
            explicit registration(const tutorial& t);

            registration(const registration&) = delete;
            registration& operator=(const registration&) = delete;

        private:
            tutorial m_tutorial;
    };
}
