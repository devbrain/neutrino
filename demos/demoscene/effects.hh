#pragma once

// The effects the gallery shows: each one's card, and how an effect puts its card there.

#include <memory>
#include <span>
#include <string_view>

#include "effects/effect_base.hh"

namespace demoscene {

/// @brief An effect as the gallery shows it: what the HUD tells of it, and how it is made.
///
/// The effect is made when it is opened and destroyed when it is left: one at a time.
struct effect_info {
    int number;                           ///< Its place among the effects: "[5/47]" in the HUD.
    std::string_view name;                ///< Its title.
    std::string_view original_file;       ///< The program it reconstructs, and its year.
    std::string_view author;              ///< Who wrote the original.
    std::string_view math_formula;        ///< The formula it draws, in a line.
    std::string_view description;         ///< What it shows, in a line.
    std::string_view controls_hint = "None"; ///< Its own keys.
    std::unique_ptr<effect_base> (*make_effect)(); ///< Makes it.
};

/// @brief Puts an effect among the gallery's. An effect's file
///        (effects/plasma_effect.cc) ends with one, in its anonymous namespace:
///
/// @code
/// const demoscene::registration card{{
///     .number = 5,
///     .name = "Multi-Wave Sine Plasma",
///     ...
///     .make_effect = []() -> std::unique_ptr<demoscene::effect_base> { return std::make_unique<plasma_effect>(); }}};
/// @endcode
///
/// The gallery shows the effects in the order of their numbers (all()); two effects with one
/// number stop it at start, with an error that names them.
class registration {
public:
    /// Registers @p e; it stays registered while the program runs.
    explicit registration(const effect_info& e);

    registration(const registration&) = delete;
    registration& operator=(const registration&) = delete;

private:
    effect_info m_effect;
};

/// @brief The effects registered, in the order of their numbers. @throws std::logic_error for
///        two effects with one number.
[[nodiscard]] std::span<const effect_info* const> all();

} // namespace demoscene
