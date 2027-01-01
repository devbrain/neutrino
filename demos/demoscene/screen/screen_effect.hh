#pragma once

#include "frame_time.hh"
#include "retrace_clock.hh"
#include "screen.hh"
#include "../gallery/effect_base.hh"
#include "../text/text_mode_canvas.hh"

#include <cstdint>
#include <source_location>

namespace demoscene {

/// What the base does with the screen before each of a program's frames.
enum class frame_start : std::uint8_t {
    keep,                                   ///< leaves it as the last frame left it, as the display does
    clear,                                  ///< clears it, as a framework that clears before each frame does
};

namespace detail {

/// What a screen is made from: a display, or a text mode.
template <typename Screen>
struct display_of;

template <>
struct display_of <screen> {
    using type = display;
};

template <>
struct display_of <text_mode_canvas> {
    using type = text_mode;
};

} // namespace detail

/**
 * @brief A ported program on its display: the screen the display gives it, and the program's
 *        frame a vertical retrace.
 *
 * update() calls keys() once with the frame's input, then does each retrace the time brings
 * (a long frame catches up 8 at most): a text screen's cursor blinks with it, the screen is
 * cleared if the program's frames start clear, and frame() does the program's work. render()
 * shows the screen over the viewport. time() is the frame's time, the frames before it and the
 * display's retraces a second; each family's own time is made from it (frame_time.hh).
 *
 * screen_effect is a program on a screen of palette indices made from a display (display.hh);
 * text_screen_effect one on a VGA text screen in a text mode, 70 retraces a second.
 *
 * What every port shares, so the programs' docs leave it out: a program that ran until a key,
 * or until Esc, runs here until its card is left; one that ran as fast as the machine let it
 * does a pass a retrace; a text-mode program starts on a clear screen, its cursor at the top
 * left, as what DOS left on the screen before it is not known.
 */
template <typename Screen>
class basic_screen_effect : public effect_base {
public:
    /// What the screen is made from.
    using display_type = typename detail::display_of <Screen>::type;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) final;
    void render(const neutrino::rect& viewport) final;

protected:
    /// A program on a screen of @p d, its frames starting as @p start says, made by the class at
    /// @p made_in (effect_base). Needs the application running (the screen).
    explicit basic_screen_effect(display_type d, frame_start start = frame_start::keep,
                                 std::source_location made_in = std::source_location::current());

    [[nodiscard]] Screen& screen() noexcept { return m_screen; }
    [[nodiscard]] const Screen& screen() const noexcept { return m_screen; }
    /// The screen made again as its display starts it, as a program setting its mode again
    /// gets it.
    Screen& new_screen();
    /// The time of the frame being done, or of the next one before the retraces.
    [[nodiscard]] frame_time time() const noexcept { return {m_frames, m_clock.per_second()}; }

private:
    /// The program's keys, once a frame, before its retraces; none by default.
    virtual void keys(const neutrino::input_snapshot& in);
    /// The program's work for one retrace.
    virtual void frame() = 0;

    display_type m_display;
    Screen m_screen;
    retrace_clock m_clock;
    frame_start m_start;
    std::uint64_t m_frames = 0;
};

/// A program on a screen of palette indices.
using screen_effect = basic_screen_effect <screen>;
/// A program on a VGA text screen.
using text_screen_effect = basic_screen_effect <text_mode_canvas>;

extern template class basic_screen_effect <screen>;
extern template class basic_screen_effect <text_mode_canvas>;

} // namespace demoscene
