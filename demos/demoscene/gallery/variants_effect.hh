#pragma once

#include "effect_base.hh"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

/**
 * @brief The effect of a card that shows the effects of several programs, each in a source of
 *        its own: one is shown at a time, and Space moves to the next, around the end.
 *
 * A variant is made when it is shown and destroyed when it is left, as the gallery makes and
 * destroys effects, so each one starts as its program did. What is shown answers update, render,
 * math_formula, description and source_file. Space is the card's: a variant's update() sees every
 * key but it.
 */
class variants_effect final : public effect_base {
public:
    /// Makes a variant.
    using make_variant = std::unique_ptr <effect_base> (*)();

    /// Shows the first of @p variants.
    /// @throws std::invalid_argument for none, or for an empty maker among them.
    /// @throws std::logic_error when the first makes no effect.
    explicit variants_effect(std::vector <make_variant> variants);

    /// What a maker throws passes through; std::logic_error when the next makes no effect.
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;
    [[nodiscard]] std::string_view source_file() const noexcept override;

    /// The variant shown, counted from 0.
    [[nodiscard]] std::size_t shown() const noexcept { return m_shown; }

private:
    // Variant @p index, made. @throws std::logic_error for no effect.
    [[nodiscard]] std::unique_ptr <effect_base> make(std::size_t index) const;

    std::vector <make_variant> m_variants;
    std::size_t m_shown = 0;
    std::unique_ptr <effect_base> m_effect;
};

} // namespace demoscene
