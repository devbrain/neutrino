#pragma once

#include <euler/core/types.hh>

#include <cmath>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <stdexcept>

namespace demoscene {

/// The wave a sine table holds.
enum class wave {
    sine,
    cosine
};

/// How an integer sine table rounds its entries.
enum class table_rounding {
    nearest,        ///< halves away from 0, as Pascal's round and std::lround
    toward_zero     ///< as Pascal's trunc and a C cast
};

/// The shape of a sine table: entry i is amplitude · wave(2·turns·i·π / period), rounded,
/// plus the offset.
struct sine_table_params {
    double amplitude = 1;
    int offset = 0;
    int turns = 1;                  ///< the waves across one period
    std::size_t period = 0;         ///< the entries a period spans; 0: the table's size
    wave shape = wave::sine;
    table_rounding rounding = table_rounding::nearest;  ///< for integer tables; a floating table is not rounded
};

/**
 * @brief Fills @p table, any random-access range of integers or reals, with the wave @p params
 *        describe.
 *
 * The angle is double(2·turns·i)·π / period, which is the double every port that writes its
 * angle as 2kπ·i / n gets, in whatever order it multiplies: doubling is exact, so 2π·i, i·2·π
 * and (2i)·π round to the same double. An integer entry is the rounding of amplitude · wave,
 * plus the offset, converted to the table's type as the ports convert it, so a byte table's 256
 * wraps to 0; a floating one is amplitude · wave + offset, converted.
 *
 * @throws std::invalid_argument for turns below 1.
 */
template <std::ranges::random_access_range Table>
    requires std::integral <std::ranges::range_value_t <Table>> ||
             std::floating_point <std::ranges::range_value_t <Table>>
void fill_sine_table(Table&& table, const sine_table_params& params) {
    using T = std::ranges::range_value_t <Table>;
    if (params.turns < 1) {
        throw std::invalid_argument("fill_sine_table: turns below 1");
    }
    const auto size = static_cast <std::size_t>(std::ranges::size(table));
    const std::size_t twice_turns = 2 * static_cast <std::size_t>(params.turns);
    const auto period = static_cast <double>(params.period == 0 ? size : params.period);
    const auto entries = std::ranges::begin(table);
    for (std::size_t i = 0; i < size; ++i) {
        const double angle = static_cast <double>(twice_turns * i) * euler::constants <double>::pi / period;
        const double value = params.amplitude * (params.shape == wave::sine ? std::sin(angle) : std::cos(angle));
        auto& entry = entries[static_cast <std::ranges::range_difference_t <Table>>(i)];
        if constexpr (std::floating_point <T>) {
            entry = static_cast <T>(value + params.offset);
        } else if (params.rounding == table_rounding::nearest) {
            entry = static_cast <T>(std::lround(value) + params.offset);
        } else {
            entry = static_cast <T>(static_cast <long>(value) + params.offset);
        }
    }
}

} // namespace demoscene
