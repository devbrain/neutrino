#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>

#include <string_view>

namespace demoscene {

/**
 * @brief Base interface for educational demoscene effects.
 *
 * An effect lives while it is shown: the gallery makes it when it is opened (its constructor
 * starts it) and destroys it when it is left. What the HUD tells of it is its registration's
 * effect_info (effects.hh).
 */
class effect_base {
public:
    virtual ~effect_base() = default;

    /**
     * @brief Update simulation and handle effect-specific input.
     */
    virtual void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) = 0;

    /**
     * @brief Render the effect into the designated viewport (e.g. 640x400 or scaled).
     */
    virtual void render(const neutrino::rect& viewport) = 0;

    /// The formula of what is shown now, for an effect whose formula changes with it; empty,
    /// the default, for the one in its effect_info.
    [[nodiscard]] virtual std::string_view math_formula() const noexcept { return {}; }
    /// What is shown now, for an effect whose description changes with it; empty, the default,
    /// for the one in its effect_info.
    [[nodiscard]] virtual std::string_view description() const noexcept { return {}; }
};

} // namespace demoscene
