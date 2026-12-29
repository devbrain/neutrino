#pragma once

#include "effects/effect_base.hh"
#include "retrace_clock.hh"
#include "retro_random.hh"

#include <neutrino/video/canvas/canvas.hh>

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/**
 * @brief What Johan Gardhage's RETRO library (retro-demoeffects) gives a program, for a port of
 *        one: a framebuffer of 320x240 palette indices; 256 colours, all black until the
 *        program sets them; a frame a retrace of a 60 Hz display, as the library waits for
 *        vsync; and its random numbers.
 *
 * A program with a DEMO_Render gets the framebuffer cleared before each frame, one with a
 * DEMO_Render2 gets it as its last frame left it. Each frame is told the time since the one
 * before, 1/60 s; the first is told 0 s, as the library's clock starts at its first reading. The
 * framebuffer shows at 4:3 in the middle of the viewport, as large as the viewport holds, as the
 * library's logical size keeps it, copied to the screen as RETRO_Flip copies it.
 */
class retro_program : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    static constexpr int width = 320;
    static constexpr int height = 240;

    /// What the library does with the framebuffer before each frame.
    enum class before_frame {
        clear,                              ///< DEMO_Render's programs
        keep                                ///< DEMO_Render2's
    };

    explicit retro_program(before_frame before = before_frame::clear);

    /// RETRO.framebuffer: the palette indices, row by row.
    [[nodiscard]] std::span <std::uint8_t> framebuffer() noexcept { return m_framebuffer; }
    /// RETRO_SetColor: palette entry @p color, 8 bits a component.
    void set_color(int color, std::uint8_t r, std::uint8_t g, std::uint8_t b);
    [[nodiscard]] retro_random& random() noexcept { return m_random; }

private:
    /// The program's DEMO_Render or DEMO_Render2: a frame of @p deltatime seconds.
    virtual void frame(double deltatime) = 0;

    std::array <std::uint8_t, static_cast <std::size_t>(width * height)> m_framebuffer{};
    neutrino::indexed_canvas m_screen;
    retro_random m_random;
    retrace_clock m_clock{60};
    double m_deltatime = 0;
    before_frame m_before;
};

} // namespace demoscene
