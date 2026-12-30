#pragma once

#include "effect_base.hh"
#include "../screen/display.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/canvas/canvas.hh>

namespace demoscene {

/**
 * @brief One of the gallery's own effects, drawn on a 320x200 canvas of palette indices.
 *
 * update() adds the frame's seconds to time() and passes them, with the frame's input, to
 * step(); render() lets draw() draw on the canvas and shows the canvas over the viewport.
 */
class canvas_effect : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) final;
    void render(const neutrino::rect& viewport) final;

protected:
    canvas_effect() = default;

    [[nodiscard]] neutrino::indexed_canvas& canvas() noexcept { return m_canvas; }
    [[nodiscard]] const neutrino::indexed_canvas& canvas() const noexcept { return m_canvas; }
    /// Seconds since the effect started, or since reset_time().
    [[nodiscard]] float time() const noexcept { return m_time; }
    /// Starts time() again from 0.
    void reset_time() noexcept { m_time = 0.0f; }

private:
    /// The effect's keys and motion over @p delta seconds.
    virtual void step(float delta, const neutrino::input_snapshot& in) = 0;
    /// Draws the frame on the canvas.
    virtual void draw() = 0;

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    float m_time = 0.0f;
};

} // namespace demoscene
