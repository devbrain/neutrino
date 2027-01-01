#pragma once

#include "effect_base.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/canvas/canvas.hh>

#include <optional>
#include <source_location>

namespace demoscene {

/// How many times a second a canvas_effect's frame() runs.
struct frame_rate {
    int per_second;
};

/**
 * @brief One of the gallery's own effects, drawn on a 320x200 canvas of palette indices.
 *
 * update() adds the frame's seconds to time() and passes them, with the frame's input, to
 * step(); then, for an effect made with a frame_rate, it calls frame() as many times as the
 * seconds bring at that rate, as a display's retraces would, catching up 8 at most. render()
 * lets draw() draw on the canvas and shows the canvas over the viewport. The application updates
 * the effect 120 times a second, whatever the display's rate.
 *
 * An effect whose picture builds on its last one, with trails that fade or a simulation that
 * steps, does that work in frame(), so it looks the same on any display; one that draws its
 * picture afresh does it in draw().
 */
class canvas_effect : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) final;
    void render(const neutrino::rect& viewport) final;

protected:
    /// Made by the class at @p made_in (effect_base), its frame() never called.
    explicit canvas_effect(std::source_location made_in = std::source_location::current())
        : effect_base(made_in) {}
    /// Made by the class at @p made_in, its frame() called @p rate.per_second times a second.
    explicit canvas_effect(frame_rate rate, std::source_location made_in = std::source_location::current())
        : effect_base(made_in), m_frames(retrace_clock(rate.per_second)) {}

    [[nodiscard]] neutrino::indexed_canvas& canvas() noexcept { return m_canvas; }
    [[nodiscard]] const neutrino::indexed_canvas& canvas() const noexcept { return m_canvas; }
    /// Seconds since the effect started, or since reset_time().
    [[nodiscard]] float time() const noexcept { return static_cast <float>(m_time); }
    /// Starts time() again from 0, and the frames at the effect's frame_rate as a fresh effect's.
    void reset_time() noexcept {
        m_time = 0.0;
        if (m_frames) {
            m_frames = retrace_clock(m_frames->per_second());
        }
    }

private:
    /// The effect's keys and motion over @p delta seconds.
    virtual void step(float delta, const neutrino::input_snapshot& in) = 0;
    /// One frame at the effect's frame_rate, after step().
    virtual void frame() {}
    /// Draws on the canvas before it is shown.
    virtual void draw() {}

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    std::optional <retrace_clock> m_frames;
    /// The frames' seconds summed in a double: a float's sum rounds each step by percents after a
    /// few hours and stops after three days, a double's stays far below a millisecond off for days.
    double m_time = 0.0;
};

} // namespace demoscene
