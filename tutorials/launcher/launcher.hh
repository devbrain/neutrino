//
// The launcher the tutorial series share: a card for each program of a series. Each series is a
// program of its own, neutrino_tutorials (the drawing series) and neutrino_howto (the How-to
// recipes), a launcher made with the series' names.
//

#pragma once

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>

#include <tutorials.hh>

#include <memory>
#include <span>
#include <string_view>

namespace tutorials {
    /// @brief The tutorials registered (tutorials::registration), in the order of their cards:
    ///        by part. @throws std::logic_error for two tutorials with one part.
    [[nodiscard]] std::span <const tutorial* const> all();

    /// @brief What a launcher shows of its series, and its program's name.
    struct launcher_config {
        std::string_view title;    ///< The window's title: "Neutrino Tutorials".
        std::string_view heading;  ///< The heading, on the left: "NEUTRINO TUTORIALS".
        std::string_view series;   ///< The series, on the right of the heading: "DRAWING".
        std::string_view card;     ///< Before a card's part: "PART" shows part 6 as "PART 6".
        std::string_view program;  ///< The program's name, in its usage line: "neutrino_tutorials".
    };

    /// @brief A series' launcher: a card for each tutorial. A click or Enter on a card opens
    ///        its tutorial, and Escape in the tutorial comes back to the cards; Escape on the
    ///        cards quits. `<program> 6` opens part 6 at once, over the cards.
    ///
    /// The strings of @p config are the series' literals: the launcher keeps the views.
    class launcher : public neutrino::application {
        public:
            explicit launcher(const launcher_config& config);

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override;

        private:
            launcher_config m_config;
    };
}
