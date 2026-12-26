//
// Created by igor on 26/12/2026.
//
#pragma once
/**
 * @file palette_builder.hh
 * @brief Builds a @ref palette entry by entry: single colours, gradients, other palettes,
 *        raw bytes.
 */
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <neutrino/video/color.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    /**
     * @brief Builds one @ref palette of a size fixed at the start, 1 to 256 entries.
     *
     * Every entry starts opaque black. Write entries with @ref set, @ref ramp, @ref place or
     * @ref load, in any order (a later write replaces an earlier one), then call @ref build
     * once. A colour's alpha is stored as given.
     *
     * @code{.cpp}
     * palette_builder b(256);
     * b.ramp(0, 63, {0, 0, 0}, {255, 0, 0});        // black to red across entries 0..63
     * b.place(64, ega_palette());                   // the 16 EGA colours at 64..79
     * b.load(128, bytes, palette_encoding::vga6);   // raw triples from entry 128 on
     * palette pal = std::move(b).build();
     * @endcode
     *
     * Move-only. A moved-from builder, or one that has already been built, must not be used again.
     */
    class NEUTRINO_EXPORT palette_builder {
        public:
            /**
             * @brief Start a palette of @p count entries, all opaque black.
             *
             * @throws std::runtime_error unless @p count is 1 to 256.
             */
            explicit palette_builder(int count);

            palette_builder(const palette_builder&) = delete;
            palette_builder& operator = (const palette_builder&) = delete;
            palette_builder(palette_builder&&) noexcept = default;
            palette_builder& operator = (palette_builder&&) noexcept = default;
            ~palette_builder() = default;

            /**
             * @brief Set entry @p index to @p c.
             *
             * @throws std::runtime_error when @p index is outside the palette.
             */
            void set(int index, const color& c);

            /**
             * @brief Set the entries from @p first on to @p colors, one entry per colour.
             *
             * @throws std::runtime_error when @p colors is empty, or the run does not fit in the
             *         palette.
             */
            void set(int first, std::span <const color> colors);

            /**
             * @brief A gradient from @p from at entry @p first to @p to at entry @p last.
             *
             * The entries between step evenly, each channel (alpha included) rounded to the
             * nearest value. Entry @p first is @p from; when @p first equals @p last, that is
             * the one entry written.
             *
             * @throws std::runtime_error when @p first is after @p last, or either is outside
             *         the palette.
             */
            void ramp(int first, int last, const color& from, const color& to);

            /**
             * @brief Copy every colour of @p bank into the entries from @p first on: a 16-colour
             *        bank inside a 256-colour palette, say.
             *
             * @throws std::runtime_error when @p bank has no colours, or they do not fit.
             */
            void place(int first, const palette& bank);

            /**
             * @brief Set the entries from @p first on from a headerless table of RGB triples, as
             *        @ref load_palette reads one. Every entry is opaque.
             *
             * @throws std::runtime_error when @p bytes is empty or not a multiple of 3, when the
             *         entries do not fit, or when a @c vga6 channel exceeds 63.
             */
            void load(int first, std::span <const std::uint8_t> bytes, palette_encoding enc);

            /// @brief The number of entries.
            [[nodiscard]] int size() const noexcept;

            /**
             * @brief Finish and return the palette.
             *
             * Called on an rvalue (`std::move(builder).build()`), as @ref image_builder's is.
             *
             * @throws std::runtime_error if SDL cannot make the palette.
             */
            [[nodiscard]] palette build() &&;

        private:
            // The entries [first, first + count) must lie in the palette.
            void check_run(int first, std::size_t count) const;

            std::vector <color> m_colors;
    };
}
