//
// The drawing series' launcher: neutrino_tutorials.
//

#pragma once

#include <launcher.hh>

namespace tutorials {
    /// @brief The drawing series' cards: `neutrino_tutorials 6` opens part 6 at once.
    class drawing_launcher final : public launcher {
        public:
            drawing_launcher()
                : launcher({.title = "Neutrino Tutorials",
                            .heading = "NEUTRINO TUTORIALS",
                            .series = "DRAWING",
                            .card = "PART",
                            .program = "neutrino_tutorials"}) {
            }
    };
}
