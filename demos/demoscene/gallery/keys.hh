#pragma once

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>

#include <concepts>
#include <cstddef>
#include <type_traits>

namespace demoscene {

/// 1 while only @p plus is held, -1 while only @p minus is, 0 while both or neither: a value
/// moves by `rate * delta * held_axis(in, minus, plus)` while its keys are held.
[[nodiscard]] inline float held_axis(const neutrino::input_snapshot& in, neutrino::key minus,
                                     neutrino::key plus) noexcept {
    return (in.held(plus) ? 1.0f : 0.0f) - (in.held(minus) ? 1.0f : 0.0f);
}

/// held_axis() of the arrow keys: x is 1 while only Right is held and -1 while only Left is, y is
/// 1 while only Down is held and -1 while only Up is, so a point on the screen moves by
/// `rate * delta * held_arrows(in)`.
[[nodiscard]] inline euler::vec2 <float> held_arrows(const neutrino::input_snapshot& in) noexcept {
    return {held_axis(in, neutrino::key::left, neutrino::key::right),
            held_axis(in, neutrino::key::up, neutrino::key::down)};
}

/// held_axis() of the + and - keys, each either the main row's (= and -) or the keypad's.
[[nodiscard]] inline float held_plus_minus(const neutrino::input_snapshot& in) noexcept {
    const bool plus = in.held(neutrino::key::equals) || in.held(neutrino::key::kp_plus);
    const bool minus = in.held(neutrino::key::minus) || in.held(neutrino::key::kp_minus);
    return (plus ? 1.0f : 0.0f) - (minus ? 1.0f : 0.0f);
}

/// How count_after_plus_minus() moves a count: by @c step a press, from @c least to @c most.
struct plus_minus_params {
    std::size_t step;
    std::size_t least;
    std::size_t most;
};

/// @p count, @p p.step more when + was pressed this frame and @p p.step fewer when - was, held
/// from @p p.least to @p p.most: `m_count = count_after_plus_minus(in, m_count, {...})`.
[[nodiscard]] inline std::size_t count_after_plus_minus(const neutrino::input_snapshot& in, std::size_t count,
                                                       const plus_minus_params& p) noexcept {
    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        count = euler::min(p.most, count + p.step);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        count = count >= p.least + p.step ? count - p.step : p.least;
    }
    return count;
}

/// The value @p step places after @p value in 0, 1, ..., @p count - 1, wrapping round at both
/// ends: `m_theme = cycle(m_theme, theme_count)` takes the next theme, `cycle(..., -1)` the
/// one before.
template <std::integral T>
[[nodiscard]] constexpr T cycle(T value, std::type_identity_t <T> count, int step = 1) noexcept {
    const auto n = static_cast <long long>(count);
    return static_cast <T>(((static_cast <long long>(value) + step) % n + n) % n);
}

/// cycle() of an enumeration whose values run from 0 to @p count - 1:
/// `m_mode = cycle(m_mode, mode::count)`.
template <typename E>
    requires std::is_enum_v <E>
[[nodiscard]] constexpr E cycle(E value, E count, int step = 1) noexcept {
    using underlying = std::underlying_type_t <E>;
    return static_cast <E>(cycle(static_cast <underlying>(value), static_cast <underlying>(count), step));
}

} // namespace demoscene
