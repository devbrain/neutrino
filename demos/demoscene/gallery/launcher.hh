//
// The demoscene gallery's launcher: neutrino_demo_demoscene.
//

#pragma once

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>

#include <cstddef>
#include <memory>
#include <optional>

namespace demoscene {
    /// @brief The demoscene gallery: a card for each effect (effects.hh). A click or Enter on a
    ///        card opens its effect, where Tab and Backspace step to the others; Escape in the
    ///        effect comes back to the cards, with the effect shown last focused; Escape on the
    ///        cards quits. `neutrino_demo_demoscene 5` opens effect 5 at once, over the cards.
    class launcher final : public neutrino::application {
        public:
            launcher();

            /// @brief The number of the effect on screen; none while the cards are.
            [[nodiscard]] std::optional <int> shown_effect() const;

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override;

        private:
            /// The index in all() of the effect on screen, kept by the gallery; the cards
            /// clear it when they come back.
            std::optional <std::size_t> m_shown;
    };
}
