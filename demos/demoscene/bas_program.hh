#pragma once

#include "mode13h_program.hh"
#include "retrace_task.hh"

#include <neutrino/input/keys.hh>

#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

/**
 * @brief A port of one of Bas van Gaalen's mode-13h programs that ran from start to end: the
 *        program a retrace_task, waiting for the retraces where it waited, and the routines of
 *        his units it calls, as they did it.
 *
 * The program's run() starts with the base's first frame, and when it ends the next run starts
 * in the same frame, as if the program were started again. It runs on the mode13h_program's
 * virtual screen and DAC, and its work for a frame is what it does from the retrace before to
 * the one it waits for. Enter is the key it reads: a press waits in the buffer until the
 * program takes it; what a run leaves there goes with it, as DOS's shell would read it.
 *
 * Its time of day starts at a whole second with the run and moves 1/70 s a retrace: the work
 * for retrace j happens at the end of retrace j - 1, (j - 1)/70 s in, unless a waitkey went on
 * in it as a second turned, which it did at that second.
 */
class bas_program : public mode13h_program {
public:
    /// u_pal's pal_type: DAC entries' red, green and blue, 6 bits each.
    using pal_type = std::array <std::array <std::uint8_t, 3>, 256>;

    bas_program(const bas_program&) = delete;   // the run's coroutines hold this
    bas_program& operator=(const bas_program&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;

protected:
    bas_program();

    /// The program from its start.
    virtual retrace_task run() = 0;

    // ---- u_vga ----------------------------------------------------------------------------

    /// setvideo($13): the screen cleared and the DAC as the BIOS sets it for the mode.
    void setvideo();
    /// displaypic: the @p w by @p h picture @p pic, row by row, with its top left at (@p x, @p y).
    /// @throws std::out_of_range for a picture that is not all on the screen, or shorter than
    ///         @p w times @p h.
    void displaypic(int x, int y, std::span <const std::uint8_t> pic, int w, int h);
    /// setrgb: DAC entry @p index from @p r, @p g and @p b, the low 6 bits of each.
    void setrgb(std::uint8_t index, int r, int g, int b);
    /// vretrace: waits for the next vertical retrace.
    [[nodiscard]] auto vretrace() noexcept { return m_runner.vertical_retrace(); }
    /// The retraces the run has waited for.
    [[nodiscard]] std::uint64_t retraces() const noexcept { return m_retraces; }

    // ---- u_pal ----------------------------------------------------------------------------

    /// setpal: the DAC's 256 entries from @p pal.
    void setpal(const pal_type& pal);
    /// getpal: the DAC's 256 entries.
    [[nodiscard]] pal_type getpal() const;
    /// clearpal: every DAC entry black.
    void clearpal();
    /// cyclepal: entries @p start to @p end turned round by one, up for a positive @p dir (the
    /// last to the first) and down otherwise.
    void cyclepal(std::uint8_t start, std::uint8_t end, int dir);
    /// fadeup: from black to @p pal in 64 retraces, entry by entry pal·k div 64 for k = 1 to 64,
    /// each set after the retrace it was worked out before.
    retrace_task fadeup(pal_type pal);
    /// fadedown: from the DAC's colours to black in 64 retraces, pal·k div 64 for k = 63 to 0.
    retrace_task fadedown();
    /// fademax: from the DAC's colours to white in 64 retraces, (63 - pal)·k div 64 + pal for
    /// k = 1 to 64.
    retrace_task fademax();
    /// fadepal: from the DAC's colours to @p pal in 64 retraces, pal + (from - pal)·k / 64 for
    /// k = 63 to 0, the quotient truncated towards 0.
    retrace_task fadepal(pal_type pal);

    // ---- u_kb -----------------------------------------------------------------------------

    /// keypressed: whether a key waits in the buffer.
    [[nodiscard]] bool keypressed() const noexcept { return m_key; }
    /// clearkeybuf: the buffer emptied.
    void clearkeybuf() noexcept { m_key = false; }
    /// waitkey: until a key waits, or, for @p seconds other than 0, until the time of day in
    /// whole seconds passes the one it was called in by @p seconds; then the buffer emptied.
    /// Called in second s, it goes on in retrace 70·(s + seconds + 1), as that second turns,
    /// unless a key comes first: at once for a negative @p seconds.
    retrace_task waitkey(int seconds);

private:
    void frame() final;

    pal_type m_dac{};                        // what the DAC holds, as the program reads it back
    retrace_runner m_runner;
    std::uint64_t m_retraces = 0;
    std::uint64_t m_now = 0;                 // the time of day, in retraces since the run started
    bool m_key = false;                      // the programs only ask whether one waits
};

} // namespace demoscene
