//
// Created by igor on 26/12/2026.
//

#pragma once

/**
 * @file pixel_color.hh
 * @brief What a CPU canvas's drawing calls take: a colour or a palette entry, and the draw
 *        function of its pixel modes.
 */

#include <concepts>
#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>

#include <neutrino/neutrino_export.h>
#include <neutrino/video/color.hh>

namespace neutrino {
    /// A number a palette entry is given as: an integer type but bool, or an unscoped enum
    /// (`enum COLORS { BLACK, BLUE, ... }`). A bool, a floating-point number or a scoped enum
    /// is not.
    template <typename T>
    concept palette_entry = (std::integral <T> && !std::same_as <T, bool>)
                            || (std::is_enum_v <T> && std::is_convertible_v <T, int>);

    /**
     * @brief The colour an indexed canvas's drawing call takes: a @ref color, or a number
     *        0-255, an entry of its palette. A program never names it: it passes `colors::red`
     *        or `4`.
     *
     * A number is written as it is; a colour is stored as the nearest entry of the palette.
     */
    class NEUTRINO_EXPORT pixel_color {
        public:
            /// A colour.
            pixel_color(const color& c) noexcept; // NOLINT(google-explicit-constructor)
            /// A palette entry (see palette_entry). Throws std::invalid_argument outside 0-255.
            template <palette_entry I>
            pixel_color(I index) // NOLINT(google-explicit-constructor)
                : m_index(entry(index)) {
            }

            /// True for a palette entry.
            [[nodiscard]] bool is_index() const noexcept { return m_index >= 0; }
            /// The palette entry; for a colour, meaningless.
            [[nodiscard]] std::uint8_t index() const noexcept { return static_cast <std::uint8_t>(m_index); }
            /// The colour; for a palette entry, meaningless.
            [[nodiscard]] const color& rgba() const noexcept { return m_color; }

        private:
            /// @p index as an entry. Throws std::invalid_argument outside 0-255.
            template <palette_entry I>
            [[nodiscard]] static int entry(I index) {
                if constexpr (std::is_enum_v <I>) {
                    return entry(static_cast <std::underlying_type_t <I>>(index));
                } else {
                    // Compared wide, so no type's range makes a comparison always true.
                    if constexpr (std::is_signed_v <I>) {
                        if (const auto wide = static_cast <long long>(index); wide < 0 || wide > 255) {
                            refuse(std::to_string(wide));
                        }
                    } else {
                        if (const auto wide = static_cast <unsigned long long>(index); wide > 255u) {
                            refuse(std::to_string(wide));
                        }
                    }
                    return static_cast <int>(index);
                }
            }
            [[noreturn]] static void refuse(const std::string& index);

            color m_color{};
            int m_index = -1;
    };

    /// The colour a pixel takes under a canvas's set_draw_function(): from its place, the colour
    /// drawn there and the colour under it.
    using draw_function = std::function <color(int x, int y, const color& drawn, const color& under)>;
}
