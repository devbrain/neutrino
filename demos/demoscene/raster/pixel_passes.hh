#pragma once

#include "../geometry/fixed16.hh"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>

/**
 * Passes over a screen's palette indices: through a table, through a map of offsets, row
 * copies and the fires' four-tap means.
 */
namespace demoscene {

/// The part [first, end) of a run of pixels that falls on a row or column of the screen.
template <std::integral T>
struct clipped_run {
    T first;
    T end;

    [[nodiscard]] constexpr bool empty() const noexcept { return first >= end; }
};

/// The run [@p first, @p end) cut to [0, @p size).
template <std::integral T>
[[nodiscard]] constexpr clipped_run <T> clip_run(T first, T end, T size) noexcept {
    return {std::max(first, T{0}), std::min(end, size)};
}

/// A table of what each palette index becomes.
using index_table = std::array <std::uint8_t, 256>;

/// Each of @p pixels through @p table.
inline void remap_indices(std::span <std::uint8_t> pixels, const index_table& table) noexcept {
    for (std::uint8_t& p : pixels) {
        p = table[p];
    }
}

/// Each index times @p numerator / @p denominator in 16.16 fixed point, as the oldskewlish
/// framework attenuates: c · (numerator · 65536 / denominator) >> 16.
/// @throws std::invalid_argument for a @p denominator of 0, or a factor outside 0 to 1.
[[nodiscard]] constexpr index_table attenuate_table(int numerator, int denominator) {
    if (denominator == 0 || numerator < 0 || numerator > denominator) {
        throw std::invalid_argument("attenuate_table: a factor outside 0 to 1");
    }
    const fixed16 factor = fixed16::of(numerator) / denominator;
    index_table table{};
    for (std::size_t c = 0; c < table.size(); ++c) {
        table[c] = static_cast <std::uint8_t>((factor * static_cast <int>(c)).floor());
    }
    return table;
}

/// Each index less @p step, 0 where it is not above @p step.
/// @throws std::invalid_argument for a negative @p step.
[[nodiscard]] constexpr index_table decay_table(int step) {
    if (step < 0) {
        throw std::invalid_argument("decay_table: a negative step");
    }
    index_table table{};
    for (std::size_t c = 0; c < table.size(); ++c) {
        const int i = static_cast <int>(c);
        table[c] = static_cast <std::uint8_t>(i > step ? i - step : 0);
    }
    return table;
}

/**
 * Each pixel of @p dst the pixel of @p source at its offset in @p offsets: dst[i] =
 * source[offsets[i]], as the wormholes look their maps up. Where it throws, it writes nothing.
 * @throws std::invalid_argument for fewer offsets than pixels.
 * @throws std::out_of_range for an offset past @p source.
 */
template <std::ranges::random_access_range Offsets>
    requires std::ranges::sized_range <Offsets> && std::integral <std::ranges::range_value_t <Offsets>>
void gather(std::span <std::uint8_t> dst, const Offsets& offsets, std::span <const std::uint8_t> source) {
    if (static_cast <std::size_t>(std::ranges::size(offsets)) < dst.size()) {
        throw std::invalid_argument("gather: fewer offsets than pixels");
    }
    const auto first = std::ranges::begin(offsets);
    const auto past = [&source](auto at) {
        return std::cmp_less(at, 0) || std::cmp_greater_equal(at, source.size());
    };
    if (std::any_of(first, first + static_cast <std::ptrdiff_t>(dst.size()), past)) {
        throw std::out_of_range("gather: an offset past the source");
    }
    for (std::size_t i = 0; i < dst.size(); ++i) {
        dst[i] = source[static_cast <std::size_t>(first[static_cast <std::ptrdiff_t>(i)])];
    }
}

/**
 * The rows of @p from, @p width pixels each, copied into @p to from its row @p first_row on, as
 * many as fit in both.
 * @throws std::invalid_argument for a @p width of no pixels, or a @p first_row above the first.
 */
inline void copy_rows(std::span <std::uint8_t> to, std::span <const std::uint8_t> from, int width, int first_row) {
    if (width <= 0 || first_row < 0) {
        throw std::invalid_argument("copy_rows: rows of no pixel, or one above the first");
    }
    const auto columns = static_cast <std::size_t>(width);
    const auto first = static_cast <std::size_t>(first_row);
    const std::size_t rows_to = to.size() / columns;
    if (first >= rows_to) {
        return;
    }
    const std::size_t rows = std::min(from.size() / columns, rows_to - first);
    std::copy_n(from.begin(), rows * columns, to.subspan(first * columns).begin());
}

/// Where mean4_in_place takes its means: a box of the screen, the four pixels each mean sums
/// and where it goes, as offsets in the screen's memory from the pixel.
struct mean4_params {
    int first_row = 0;
    int end_row = 0;                        ///< past the last row
    int first_column = 0;
    int end_column = 0;                     ///< past the last column
    std::array <std::ptrdiff_t, 4> taps{};  ///< the pixels summed; one outside the screen is 0
    std::ptrdiff_t store = 0;               ///< where the mean goes
};

/**
 * The fires' four-tap mean, in place: for each pixel of the box, row by row from the top and
 * left to right, the sum of its four taps over 4 goes through @p decay(mean) to its store. The
 * taps are offsets in the screen's memory, so a tap left of a row's first column reads the end
 * of the row above, as the programs read it; a pass reads what it has stored already where its
 * taps reach back over it. Where it throws, it writes nothing. RETRO's blur, mean_blur() in
 * raster/fire_blur.hh, is the same idea with any taps, its edges chosen and its mean stored on
 * the pixel itself.
 * @throws std::invalid_argument for a @p width of no pixels, or a box not on the screen.
 * @throws std::out_of_range for a store outside the screen.
 */
template <typename Decay>
void mean4_in_place(std::span <std::uint8_t> pixels, int width, const mean4_params& params, Decay&& decay) {
    if (width <= 0) {
        throw std::invalid_argument("mean4_in_place: rows of no pixel");
    }
    const auto size = static_cast <std::ptrdiff_t>(pixels.size());
    if (params.first_row >= params.end_row || params.first_column >= params.end_column) {
        return;
    }
    if (params.first_row < 0 || params.first_column < 0 || params.end_column > width ||
        static_cast <std::ptrdiff_t>(params.end_row) * width > size) {
        throw std::invalid_argument("mean4_in_place: a box not on the screen");
    }
    const std::ptrdiff_t first_store = static_cast <std::ptrdiff_t>(params.first_row) * width +
                                       params.first_column + params.store;
    const std::ptrdiff_t last_store = static_cast <std::ptrdiff_t>(params.end_row - 1) * width +
                                      params.end_column - 1 + params.store;
    if (first_store < 0 || last_store >= size) {
        throw std::out_of_range("mean4_in_place: a store outside the screen");
    }
    for (int y = params.first_row; y < params.end_row; ++y) {
        for (int x = params.first_column; x < params.end_column; ++x) {
            const std::ptrdiff_t at = static_cast <std::ptrdiff_t>(y) * width + x;
            int sum = 0;
            for (const std::ptrdiff_t tap : params.taps) {
                const std::ptrdiff_t from = at + tap;
                sum += from >= 0 && from < size ? pixels[static_cast <std::size_t>(from)] : 0;
            }
            pixels[static_cast <std::size_t>(at + params.store)] = static_cast <std::uint8_t>(decay(sum / 4));
        }
    }
}

/// The decay of the fires and trails that lose one a pass: a mean above 0 less 1.
[[nodiscard]] constexpr int less_one(int mean) noexcept {
    return mean > 0 ? mean - 1 : 0;
}

} // namespace demoscene
