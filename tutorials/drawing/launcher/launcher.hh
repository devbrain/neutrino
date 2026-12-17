//
// The tutorials' launcher: neutrino_tutorials.
//

#pragma once

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>

#include <tutorials.hh>

#include <memory>
#include <span>

namespace tutorials {
    /// @brief The tutorials registered (tutorials::registration), in the order of their cards:
    ///        by part. @throws std::logic_error for two tutorials with one part.
    [[nodiscard]] std::span <const tutorial* const> all();

    /// @brief The tutorials' launcher: a card for each tutorial. A click or Enter on a card opens
    ///        its tutorial, and Escape in the tutorial comes back to the cards; Escape on the
    ///        cards quits. `neutrino_tutorials 6` opens part 6 at once, over the cards.
    class launcher final : public neutrino::application {
        public:
            launcher();

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override;
    };
}
