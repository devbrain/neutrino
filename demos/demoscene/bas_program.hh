#pragma once

#include "screen/screen_effect.hh"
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
 * in the same frame, as if the program were started again. It runs on mode 13h's screen and
 * DAC, its frames keeping the screen as the last left it, and its work for a frame is what it
 * does from the retrace before to the one it waits for. Enter is the key it reads: a press waits
 * in the buffer until the program takes it; what a run leaves there goes with it, as DOS's shell
 * would read it.
 *
 * Its time of day is 12:00:00.00 as the first run starts and moves 1/70 s a retrace, on from
 * one run to the next, as a PC's clock goes on when a program is started again: the work for
 * the j-th retrace from that start happens at the end of the one before, (j - 1)/70 s in,
 * unless a waitkey went on in it as a second turned, which it did at that second.
 */
class bas_program : public screen_effect {
public:
    /// u_pal's pal_type: the DAC's 256 entries.
    using pal_type = std::array <dac_color, 256>;

    /// u_pal's step from @p a towards @p b: each component a + (b - a)·k / 64, the quotient
    /// truncated towards 0, as idiv truncated it.
    [[nodiscard]] static constexpr dac_color fade_step(const dac_color& a, const dac_color& b, int k) noexcept {
        const auto step = [k](int from, int to) { return from + (to - from) * k / 64; };
        return {step(a.r, b.r), step(a.g, b.g), step(a.b, b.b)};
    }
    /// fade_step() of each entry of @p from towards the same of @p to.
    [[nodiscard]] static pal_type fade_step(const pal_type& from, const pal_type& to, int k) noexcept;

    /// u_vga's spriterec: a picture drawn at (xpos, ypos), last drawn at (px, py).
    struct sprite_rec {
        int px = 0;
        int py = 0;
        int xpos = 0;
        int ypos = 0;
        int xsize = 0;
        int ysize = 0;
        std::span <const std::uint8_t> buf;     ///< xsize·ysize pixels, row by row
        int seethru = -1;                       ///< the colour not drawn; -1 draws them all
        bool transparant = false;               ///< or-ed into the screen, not over it
    };

    bas_program(const bas_program&) = delete;   // the run's coroutines hold this
    bas_program& operator=(const bas_program&) = delete;

protected:
    bas_program();

    /// The program from its start.
    virtual retrace_task run() = 0;

    // ---- u_vga ----------------------------------------------------------------------------

    /// setvideo($13): the screen cleared, and the DAC and the rows' scanlines as the BIOS sets
    /// them for the mode.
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
    /// cls: @p dest filled with 0.
    static void cls(std::span <std::uint8_t> dest) noexcept;
    /// movesprabs: @p sprite to be drawn next at (@p x, @p y).
    static void movesprabs(sprite_rec& sprite, int x, int y) noexcept;
    /// putback: where @p sprite was last drawn, the 320-wide @p from copied over @p to.
    /// @throws std::out_of_range for a place that is not all on both.
    static void putback(std::span <const std::uint8_t> from, std::span <std::uint8_t> to,
                        const sprite_rec& sprite);
    /// putsprite: @p sprite drawn at its place on the 320-wide @p dest, its seethru colour left
    /// out, or-ed in if it is transparant; that place is then the one it was last drawn at.
    /// @throws std::out_of_range for a place that is not all on @p dest, or a picture shorter than
    ///         its size.
    static void putsprite(sprite_rec& sprite, std::span <std::uint8_t> dest);
    /// flip: @p from copied over the start of @p to.
    /// @throws std::out_of_range for a @p to shorter than @p from.
    static void flip(std::span <const std::uint8_t> from, std::span <std::uint8_t> to);
    /// vga_fill: the rectangle from (@p x1, @p y1) to (@p x2, @p y2), both included, of the
    /// 320-wide @p dest in @p color.
    /// @throws std::out_of_range for a rectangle that is not all on @p dest.
    static void vga_fill(std::span <std::uint8_t> dest, int x1, int y1, int x2, int y2, std::uint8_t color);
    /// scalepic: the @p w by @p h picture @p pic drawn by nearest pixels into the rectangle
    /// from (@p x1, @p y1) to (@p x2, @p y2) of the 320x200 @p dest, both corners included:
    /// mirrored left to right where @p x2 is not past @p x1, top to bottom where @p y2 is not
    /// below @p y1, and clipped to 320 columns and 200 rows from the first corner. Column i of
    /// the rectangle shows the picture's round(i·w / (|x2 - x1| + 1)), worked out in six-byte
    /// Reals as the unit's compiled code did, and row j the picture's row round(j·h / (|y2 - y1|
    /// + 1)). As in that code, a rectangle 320 or more columns wide reads each row 320 - w pixels
    /// further on in the picture than the one before.
    /// @throws std::out_of_range for a rectangle that is not on @p dest, or a picture shorter
    ///         than its pixels read.
    static void scalepic(std::span <const std::uint8_t> pic, int w, int h, int x1, int y1, int x2, int y2,
                         std::span <std::uint8_t> dest);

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
    /// The fades' loop: for k from @p k_first to @p k_last, a step at a time either way,
    /// fade_step(@p from, @p to, k) set after the retrace it was worked out before.
    retrace_task fade(pal_type from, pal_type to, int k_first, int k_last);
    /// fadeup: from black to @p pal in 64 retraces, fade(black, pal, 1, 64): entry by entry
    /// pal·k div 64.
    retrace_task fadeup(pal_type pal);
    /// fadedown: from the DAC's colours to black in 64 retraces, fade(black, from, 63, 0).
    retrace_task fadedown();
    /// fademax: from the DAC's colours to white in 64 retraces, fade(from, white, 1, 64):
    /// (63 - from)·k div 64 + from.
    retrace_task fademax();
    /// fadepal: from the DAC's colours to @p pal in 64 retraces, fade(pal, from, 63, 0):
    /// pal + (from - pal)·k / 64, the quotient truncated towards 0.
    retrace_task fadepal(pal_type pal);

    // ---- System and crt ---------------------------------------------------------------------

    /// randomize: the random seed from the time of day, its hour and minute the low word and its
    /// second and hundredths the high one.
    void randomize() noexcept;
    /// random: the next of Turbo Pascal's random numbers, 0 to @p range - 1 (0 for a @p range
    /// of 0), from a seed of 0 until randomize.
    [[nodiscard]] int random(std::uint16_t range) noexcept;
    /// delay: crt's Delay, @p milliseconds passing: it waits for the retraces they reach. Where
    /// it ends short of a retrace, the time it has had of the frame adds to the next delay's,
    /// until a retrace comes another way: a vretrace after it waits for the rest of the frame
    /// only, as a program's wait for the beam does after Delay.
    retrace_task delay(int milliseconds);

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
    void keys(const neutrino::input_snapshot& in) final;
    void frame() final;

    retrace_runner m_runner;
    std::uint64_t m_retraces = 0;
    std::uint64_t m_elapsed = 0;             // the retraces since the first run started
    std::uint64_t m_now = 0;                 // the time of day, in retraces since 12:00:00.00
    std::uint32_t m_seed = 0;                // System's RandSeed
    int m_delayed = 0;                       // the frame's time delays have had, 1000 a frame
    bool m_key = false;                      // the programs only ask whether one waits
};

} // namespace demoscene
