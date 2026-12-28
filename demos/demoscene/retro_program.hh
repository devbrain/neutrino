#pragma once

#include "effects/effect_base.hh"
#include "retrace_clock.hh"
#include "retro_random.hh"

#include <neutrino/video/canvas/canvas.hh>

namespace demoscene {

/**
 * @brief What Johan Gardhage's RETRO library (retro-demoeffects) gives a program, for a port of
 *        one: a 320x240 screen of 256 colours, all black until the program sets them, cleared
 *        before each frame; a frame a retrace of a 60 Hz display, as the library waits for vsync;
 *        and its random numbers.
 *
 * The screen shows at 4:3 in the middle of the viewport, as the library's logical size keeps it.
 */
class retro_program : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    static constexpr int width = 320;
    static constexpr int height = 240;

    retro_program();

    [[nodiscard]] neutrino::indexed_canvas& screen() noexcept { return m_screen; }
    [[nodiscard]] retro_random& random() noexcept { return m_random; }

private:
    /// The program's DEMO_Render: a frame drawn on the screen, cleared before.
    virtual void frame() = 0;

    neutrino::indexed_canvas m_screen;
    retro_random m_random;
    retrace_clock m_clock{60};
};

} // namespace demoscene
