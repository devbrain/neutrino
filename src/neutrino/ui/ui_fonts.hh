//
// Created by igor on 10/12/2026.
//

#pragma once

#include <cstdint>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <nuklearpp/nuklear.hh>

#include <neutrino/ui/engine_types.hh>

namespace neutrino::detail {
    /**
     * @brief The UI's fonts (render_model.md R59): one Nuklear font per font and the params that
     *        change its widths, made the first time it is asked for, kept until the application
     *        ends (application_scoped).
     *
     * A Nuklear font only measures: its width is measure()'s, its height the font's line height,
     * both at the params' scale. The UI scale is applied when the frame is drawn, so the same
     * font serves every UI. Main thread only.
     */
    class ui_fonts {
        public:
            ui_fonts();
            ~ui_fonts();
            ui_fonts(const ui_fonts&) = delete;
            ui_fonts& operator=(const ui_fonts&) = delete;

            /// @brief The Nuklear font for @p f, made now the first time. ENFORCE: the font is
            ///        registered; the scale is finite and positive.
            [[nodiscard]] const nk_user_font& get(const ui_font& f);

            /// @brief The font and params of a Nuklear font made here; null for any other.
            [[nodiscard]] const ui_font* font_of(const nk_user_font* native) const noexcept;

            /// @brief The default font of a UI that names none: the VGA BIOS font (8 × 16),
            ///        registered the first time it is asked for.
            [[nodiscard]] font_id default_font();

            /**
             * @brief Throws, once, what a width measured inside Nuklear threw.
             *
             * Nuklear is C: an exception must not pass through it, so a measure that throws is
             * kept, and the width is 0. Called when control is back from Nuklear (after a UI's
             * build), so the failure ends the application in order (R57).
             */
            void rethrow_failure();

        private:
            struct entry {
                nk_user_font native{};
                ui_font font;
                ui_fonts* owner{nullptr};
            };

            [[nodiscard]] static float width(nk_handle handle, float height, const char* text, int length) noexcept;

            /// What makes two fonts measure alike: the font, the scale, the letter spacing and
            /// the tab width.
            using key = std::tuple <font_id, float, int, int>;

            std::map <key, std::unique_ptr <entry>> m_fonts;
            std::unordered_map <const nk_user_font*, const entry*> m_by_native;
            std::optional <font> m_default; ///< made the first time it is asked for
            std::exception_ptr m_failure;
    };

    /// @brief The application's UI fonts. ENFORCE: the application is running.
    [[nodiscard]] ui_fonts& require_ui_fonts();
}
