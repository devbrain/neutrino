#pragma once

#include "effect_base.hh"
#include "../screen/display.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/canvas/canvas.hh>

#include <source_location>

namespace demoscene {

/**
 * @brief One of the gallery's own effects, drawn on a 320x200 canvas of palette indices.
 *
 * update() adds the frame's seconds to time() and passes them, with the frame's input, to
 * step(); render() lets draw() draw on the canvas and shows the canvas over the viewport. The
 * application updates the effect 120 times a second, whatever the display's rate.
 */
class canvas_effect : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) final;
    void render(const neutrino::rect& viewport) final;

protected:
    /// Made by the class at @p made_in (effect_base).
    explicit canvas_effect(std::source_location made_in = std::source_location::current())
        : effect_base(made_in) {}

    [[nodiscard]] neutrino::indexed_canvas& canvas() noexcept { return m_canvas; }
    [[nodiscard]] const neutrino::indexed_canvas& canvas() const noexcept { return m_canvas; }
    /// Seconds since the effect started, or since reset_time().
    [[nodiscard]] float time() const noexcept { return static_cast <float>(m_time); }
    /// Starts time() again from 0.
    void reset_time() noexcept { m_time = 0.0; }

private:
    /// The effect's keys and motion over @p delta seconds.
    virtual void step(float delta, const neutrino::input_snapshot& in) = 0;
    /// Draws the frame on the canvas.
    virtual void draw() = 0;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    /// The frames' seconds summed in a double: a float's sum rounds each step by percents after a
    /// few hours and stops after three days, a double's stays far below a millisecond off for days.
    double m_time = 0.0;
};

} // namespace demoscene
