//
// Created by igor on 17/11/2026.
//

#pragma once

#include <cstdint>

namespace neutrino {
    /// @brief The pattern a line is drawn with (see @ref neutrino::line_style "line_style").
    enum class line_pattern : std::uint8_t {
        solid,  ///< One unbroken line.
        dashed, ///< Dashes of line_style::dash pixels separated by line_style::gap pixels.
        dotted  ///< Single pixels every line_style::spacing pixels.
    };

    /**
     * @brief How draw_line() draws: solid, dashed or dotted, with the lengths of the pattern
     *        (set_line_style()).
     *
     * The lengths are in render-space pixels along the line, starting at its first point. Only
     * the lengths of the current @ref pattern are used, and set_line_style() requires them to be
     * finite and at least one pixel. Build one with solid(), dashed() or dotted(); the defaults
     * are sdlpp's, 8-pixel dashes and 4-pixel dot spacing.
     *
     * @ref offset is how far into its pattern a line starts: a dashed line with an offset of 3
     * starts 3 pixels into its first dash. Raising it moves the dashes or dots toward the
     * line's start, lowering it toward its end, so marching ants change it every frame. Any
     * finite value, negative too, taken modulo the pattern's period; set_line_style() requires
     * it finite for a dashed or dotted style.
     */
    struct line_style {
        line_pattern pattern{line_pattern::solid}; ///< Which pattern; the default draws solid lines.
        float        dash{8.0f};                   ///< dashed: the length of each dash.
        float        gap{8.0f};                    ///< dashed: the length of each gap.
        float        spacing{4.0f};                ///< dotted: the distance between dots.
        float        offset{0.0f};                 ///< dashed, dotted: how far into the pattern a line starts.

        /// @brief A solid line.
        [[nodiscard]] static constexpr line_style solid() noexcept {
            return {};
        }

        /// @brief Dashes of @p dash pixels separated by gaps of @p gap pixels, the line starting
        ///        @p offset pixels into the pattern.
        [[nodiscard]] static constexpr line_style dashed(float dash = 8.0f, float gap = 8.0f,
                                                         float offset = 0.0f) noexcept {
            line_style s;
            s.pattern = line_pattern::dashed;
            s.dash = dash;
            s.gap = gap;
            s.offset = offset;
            return s;
        }

        /// @brief Dots @p spacing pixels apart, the line starting @p offset pixels into the
        ///        pattern.
        [[nodiscard]] static constexpr line_style dotted(float spacing = 4.0f, float offset = 0.0f) noexcept {
            line_style s;
            s.pattern = line_pattern::dotted;
            s.spacing = spacing;
            s.offset = offset;
            return s;
        }

        /// @brief True when the pattern, every length and the offset are equal.
        bool operator==(const line_style&) const = default;
    };
}
