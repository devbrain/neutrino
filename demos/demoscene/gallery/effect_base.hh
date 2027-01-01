#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/base_scene.hh>

#include <source_location>
#include <string_view>

namespace demoscene {

/**
 * @brief Base interface for educational demoscene effects.
 *
 * An effect lives while it is shown: the gallery makes it when it is opened (its constructor
 * starts it) and destroys it when it is left. Its card is its registration's effect_info
 * (effects.hh); the gallery's status bar shows the source file of its program, source_file().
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
    /// The source file of the program shown, from the demoscene's directory
    /// (effects/shaded_solids/spotlit_ball.cc): the file of the class that made this effect; for
    /// an effect that shows several programs, the one shown now.
    [[nodiscard]] virtual std::string_view source_file() const noexcept { return m_source_file; }

protected:
    /// Made by the class at @p made_in, a program's class or a base between that passes on where
    /// it was made, so that it is the program's own file. A file outside the demoscene's
    /// directory is kept whole.
    explicit effect_base(std::source_location made_in = std::source_location::current()) noexcept;

private:
    std::string_view m_source_file;
};

} // namespace demoscene
