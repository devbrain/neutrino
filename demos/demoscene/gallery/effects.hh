#pragma once

// The effects the launcher and the gallery show: each one's card, and how an effect puts its card there.

#include "effect_base.hh"

#include <memory>
#include <span>
#include <string_view>

namespace demoscene {

/// @brief An effect as the launcher and the gallery show it: its card, its keys, and how it is
///        made, with a record of where it comes from and what it draws.
///
/// The effect is made when it is opened and destroyed when it is left: one at a time. The
/// card shows its number, name and summary in a BIOS font; the HUD shows its keys, and the
/// status bar its program's source file (effect_base::source_file()), in DejaVu Sans Mono. The
/// original file, author, formula and description are the effect's record: nothing shows them.
struct effect_info {
    int number;                           ///< Its place: "EFFECT 5" on its card, and
                                          ///< `neutrino_demo_demoscene 5`.
    std::string_view name;                ///< Its title.
    std::string_view summary;             ///< What it shows, in a few words: two lines of its card
                                          ///< at most.
    std::string_view original_file;       ///< The program it reconstructs, and its year.
    std::string_view author;              ///< Who wrote the original.
    std::string_view math_formula;        ///< The formula it draws.
    std::string_view description;         ///< What it shows, in a sentence.
    std::string_view controls_hint = "None"; ///< Its own keys: the HUD's.
    std::unique_ptr <effect_base> (*make_effect)(); ///< Makes it.
};

/// @brief Puts an effect among the gallery's. An effect's file
///        (effects/lens_effect.cc) ends with one, in its anonymous namespace:
///
/// @code
/// const demoscene::registration card{{
///     .number = 7,
///     .name = "Spherical Refraction Lens",
///     ...
///     .make_effect = []() -> std::unique_ptr <demoscene::effect_base> {
///         return std::make_unique <lens_effect>();
///     }}};
/// @endcode
///
/// The launcher shows the cards in the order of their numbers (all()); two effects with one
/// number stop it at start, with an error that names them. The effects are sources of the
/// launcher's object library, so each registration reaches the programs that link it.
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
[[nodiscard]] std::span <const effect_info* const> all();

} // namespace demoscene
