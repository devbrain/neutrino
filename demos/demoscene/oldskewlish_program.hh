#pragma once

#include "effects/effect_base.hh"
#include "retrace_clock.hh"
#include "retro_random.hh"
#include "screen.hh"

#include <neutrino/video/canvas/canvas.hh>

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/**
 * @brief What Pierre-Jean Turpeau's oldskewlish frameworks give a sample, for a port of one: a
 *        backbuffer of 320x200 palette indices; 256 colours, the x86 framework's VGA palette
 *        until the sample sets its own; a frame a retrace; the time; and rand(), glibc's from
 *        seed 1: no sample seeds it.
 *
 * A sample of the x86 framework (x86/x.h) runs at 70 frames a second, as the framework waits
 * for the VGA's vertical retrace under MS-DOS, and reads GetTime()'s milliseconds. One of the
 * older x framework (x/x.h), SDL only, runs at 60, a display's vsync, and is told the
 * milliseconds since the frame before, as its main loop measures them: 0 for the first.
 *
 * The backbuffer is the sample's: the framework neither clears it nor draws on it. The clock
 * starts at the first frame: a sample's console text and the pause after it, before the screen
 * opens, are not ported. The backbuffer fills the viewport, as the framework's window shows it.
 */
class oldskewlish_program : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    static constexpr int width = screen_width;
    static constexpr int height = screen_height;

    /// A sample that runs @p per_second frames a second.
    explicit oldskewlish_program(int per_second = retrace_clock::vga_per_second);

    /// The backbuffer: the palette indices, row by row, 320 a row.
    [[nodiscard]] std::span <std::uint8_t> backbuffer() noexcept { return m_backbuffer; }
    /// SetColorPalette: entry @p index as 0xRRGGBB.
    void set_color(int index, std::uint32_t rgb888);
    /// GetTime(): the milliseconds from the first frame to this one, as the framework counts them.
    [[nodiscard]] std::uint32_t time() const noexcept { return m_time; }
    /// The x framework's time step: the milliseconds since the frame before, 0 for the first.
    [[nodiscard]] float time_step() const noexcept { return m_time_step; }
    /// rand(): glibc's next number, 0 to RAND_MAX.
    [[nodiscard]] int rand() noexcept { return m_random.rand(); }
    /// GetIntRandomValue: min + rand() / (RAND_MAX / (max - min + 1)), in ints.
    [[nodiscard]] int int_random(int min, int max) noexcept {
        return min + m_random.rand() / (2147483647 / (max - min + 1));
    }
    /// GetFloatRandomValue: min + rand() / RAND_MAX · (max - min), in floats.
    [[nodiscard]] float float_random(float min, float max) noexcept {
        return min + (static_cast <float>(m_random.rand()) / static_cast <float>(2147483647)) * (max - min);
    }

private:
    /// The sample's work for one frame.
    virtual void frame() = 0;

    std::array <std::uint8_t, screen_pixel_count> m_backbuffer{};
    neutrino::indexed_canvas m_canvas;
    int m_per_second;
    retrace_clock m_clock;
    std::uint64_t m_frames = 0;
    std::uint32_t m_time = 0;
    float m_time_step = 0;
    retro_random m_random;
};

} // namespace demoscene
