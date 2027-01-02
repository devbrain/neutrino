//
// The How-to recipes' launcher: neutrino_howto.
//

#pragma once

#include <launcher.hh>

namespace tutorials {
    /// @brief The How-to recipes' cards: `neutrino_howto 13` opens recipe 13 at once. A recipe's
    ///        number is its page's place in the How-to section, then its place on the page: 13 is
    ///        the third recipe of the first page, HUD and text.
    class howto_launcher final : public launcher {
        public:
            howto_launcher()
                : launcher({.title = "Neutrino How-to",
                            .heading = "NEUTRINO HOW-TO",
                            .series = "RECIPES",
                            .card = "RECIPE",
                            .program = "neutrino_howto"}) {
            }
    };
}
