#pragma once

#include "../effect_base.hh"
#include "../../retrace_clock.hh"
#include "../../text_mode_canvas.hh"

#include <cstddef>
#include <optional>
#include <string_view>

namespace demoscene {

/**
 * @brief What Bas van Gaalen's text-mode scrollers share: the screen their program set up, and
 *        the vertical retraces they scroll on, 70 a second as in the VGA's text modes.
 *
 * update() runs the retraces a frame owes -- a long frame catches up a few at most -- and R
 * starts the scroller again. A scroller sets its screen up in start(), which its constructor
 * calls, and does one retrace's work in retrace().
 */
class retrace_scroller : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    retrace_scroller() = default;

    /// Sets the screen up as the program did at its start: new_screen() first.
    virtual void start() = 0;
    /// What the program did in one vertical retrace.
    virtual void retrace() = 0;
    /// The scroller's own keys, before the frame's retraces; none by default.
    virtual void keys(const neutrino::input_snapshot& in);

    /// A screen in @p mode as the BIOS sets it, the scroll text read from its start again.
    text_mode_canvas& new_screen(text_mode mode);
    [[nodiscard]] text_mode_canvas& screen() noexcept { return *m_screen; }
    /// Moves memory row @p row @p cells to the left; its last @p cells cells keep theirs.
    void shift_left(int row, int cells);
    /// The next character of @p text, around its end.
    [[nodiscard]] unsigned char next_char(std::string_view text);

private:
    std::optional <text_mode_canvas> m_screen;
    std::size_t m_text = 0;                     // the next character of the scroll text
    retrace_clock m_clock;
};

} // namespace demoscene
