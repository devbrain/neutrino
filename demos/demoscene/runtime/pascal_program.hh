#pragma once

#include "retrace_task.hh"
#include "turbo_pascal.hh"
#include "../raster/draw_picture.hh"
#include "../screen/screen_effect.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <array>
#include <cstdint>
#include <source_location>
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
 * unless a wait_key went on in it as a second turned, which it did at that second.
 */
class pascal_program : public screen_effect {
public:
    /// u_pal's pal_type: the DAC's 256 entries.
    using palette = dac_palette;

    /// u_pal's step from @p a towards @p b: each component a + (b - a)·k / 64, the quotient
    /// truncated towards 0, as idiv truncated it.
    [[nodiscard]] static constexpr dac_color fade_step(const dac_color& a, const dac_color& b, int k) noexcept {
        const auto step = [k](int from, int to) { return from + (to - from) * k / 64; };
        return {step(a.r, b.r), step(a.g, b.g), step(a.b, b.b)};
    }
    /// fade_step() of each entry of @p from towards the same of @p to.
    [[nodiscard]] static palette fade_step(const palette& from, const palette& to, int k) noexcept;

    /// u_vga's spriterec: a picture drawn at (x, y), last drawn at (last_x, last_y).
    struct sprite {
        int last_x = 0;
        int last_y = 0;
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        std::span <const std::uint8_t> pixels;  ///< width·height pixels, row by row
        int color_key = -1;                     ///< the colour not drawn; -1 draws them all
        bool or_into = false;                   ///< or-ed into the screen, not drawn over it

        /// u_vga's movesprabs: to be drawn next at (@p to_x, @p to_y).
        void move_to(int to_x, int to_y) noexcept {
            x = to_x;
            y = to_y;
        }
    };

    pascal_program(const pascal_program&) = delete;   // the run's coroutines hold this
    pascal_program& operator=(const pascal_program&) = delete;

protected:
    /// Made by the class at @p made_in (effect_base).
    explicit pascal_program(std::source_location made_in = std::source_location::current());

    /// The program from its start.
    virtual retrace_task run() = 0;
    /// The gallery's own keys for the program, beside Enter, the key it reads: each frame's
    /// input, before the frame's retraces. None by default.
    virtual void gallery_keys(const neutrino::input_snapshot& in);

    // ---- u_vga ----------------------------------------------------------------------------

    /// u_vga's setvideo($13): the screen cleared, and the DAC, the rows' scanlines and the CRTC's
    /// start address, split and offset as the BIOS sets them for the mode.
    void set_mode_13h();
    /// u_vga's displaypic: @p picture with its top left at (@p x, @p y).
    /// @throws std::out_of_range for a picture that is not all on the screen, or has fewer pixels
    ///         than its size.
    void draw_image(int x, int y, picture_view picture);
    /// u_vga's vretrace: waits for the next vertical retrace.
    [[nodiscard]] auto wait_retrace() noexcept { return m_runner.vertical_retrace(); }
    /// The retraces the run has waited for.
    [[nodiscard]] std::uint64_t retraces() const noexcept { return m_retraces; }
    /// u_vga's cls: @p dest filled with 0.
    static void clear(std::span <std::uint8_t> dest) noexcept;
    /// u_vga's putback: where @p s was last drawn, the 320-wide @p from copied over @p to.
    /// @throws std::out_of_range for a place that is not all on both.
    static void erase_sprite(std::span <const std::uint8_t> from, std::span <std::uint8_t> to, const sprite& s);
    /// u_vga's putsprite: @p s drawn at its place on the 320-wide @p dest, its colour key left
    /// out, or-ed in if it is or_into; that place is then the one it was last drawn at.
    /// @throws std::out_of_range for a place that is not all on @p dest, or a picture shorter than
    ///         its size.
    /// @throws std::invalid_argument for a colour key other than a colour or -1.
    static void draw_sprite(sprite& s, std::span <std::uint8_t> dest);
    /// u_vga's flip: @p from copied over the start of @p to.
    /// @throws std::out_of_range for a @p to shorter than @p from.
    static void flip(std::span <const std::uint8_t> from, std::span <std::uint8_t> to);
    /// u_vga's vga_fill: the rectangle from (@p x1, @p y1) to (@p x2, @p y2), both included, of the
    /// 320-wide @p dest in @p color. X-Sharp's xsharp::fill_rectangle() stops before its right
    /// and bottom.
    /// @throws std::out_of_range for a rectangle that is not all on @p dest.
    static void draw_rect_fill(std::span <std::uint8_t> dest, int x1, int y1, int x2, int y2, std::uint8_t color);
    /// u_vga's scalepic: @p picture drawn by nearest pixels into the rectangle from (@p x1, @p y1)
    /// to (@p x2, @p y2) of the 320x200 @p dest, both corners included: mirrored left to right
    /// where @p x2 is not past @p x1, top to bottom where @p y2 is not below @p y1, and clipped to
    /// 320 columns and 200 rows from the first corner. Column i of the rectangle shows the
    /// picture's round(i·width / (|x2 - x1| + 1)), worked out in six-byte Reals as the unit's
    /// compiled code did, and row j the picture's row round(j·height / (|y2 - y1| + 1)). As in
    /// that code, a rectangle 320 or more columns wide reads each row 320 - width pixels further
    /// on in the picture than the one before.
    /// @throws std::out_of_range for a rectangle that is not on @p dest, a picture of no pixels,
    ///         or one shorter than its pixels read.
    static void draw_image_scaled(picture_view picture, int x1, int y1, int x2, int y2,
                                  std::span <std::uint8_t> dest);

    // ---- u_pal ----------------------------------------------------------------------------

    /// u_pal's setpal: the DAC's 256 entries from @p pal.
    void set_palette(const palette& pal);
    /// u_pal's getpal: the DAC's 256 entries.
    [[nodiscard]] palette get_palette() const;
    /// u_pal's clearpal: every DAC entry black.
    void clear_palette();
    /// u_pal's cyclepal: entries @p first to @p last turned round by one, up for a positive @p dir
    /// (the last to the first) and down otherwise.
    void cycle_palette(std::uint8_t first, std::uint8_t last, int dir);
    /// The fades' loop: for k from @p k_first to @p k_last, a step at a time either way,
    /// fade_step(@p from, @p to, k) set after the retrace it was worked out before.
    retrace_task fade(palette from, palette to, int k_first, int k_last);
    /// u_pal's fadeup: from black to @p pal in 64 retraces, fade(black, pal, 1, 64): entry by
    /// entry pal·k div 64.
    retrace_task fade_in(palette pal);
    /// u_pal's fadedown: from the DAC's colours to black in 64 retraces, fade(black, from, 63, 0).
    retrace_task fade_out();
    /// u_pal's fademax: from the DAC's colours to white in 64 retraces, fade(from, white, 1, 64):
    /// (63 - from)·k div 64 + from.
    retrace_task fade_to_white();
    /// u_pal's fadepal: from the DAC's colours to @p pal in 64 retraces, fade(pal, from, 63, 0):
    /// pal + (from - pal)·k / 64, the quotient truncated towards 0.
    retrace_task fade_to(palette pal);

    // ---- System and crt ---------------------------------------------------------------------

    /// System's Randomize: the random seed from the time of day, turbo_pascal::randomize_seed().
    void randomize() noexcept;
    /// System's Random: the next of Turbo Pascal's random numbers, 0 to @p range - 1 (0 for a
    /// @p range of 0), from a seed of 0 until randomize.
    [[nodiscard]] int random(std::uint16_t range) noexcept { return m_random.random(range); }
    /// crt's Delay: @p milliseconds passing, waiting for the retraces they reach. Where it ends
    /// short of a retrace, the time it has had of the frame adds to the next delay's, until a
    /// retrace comes another way: a wait_retrace after it waits for the rest of the frame only, as
    /// a program's wait for the beam does after Delay.
    retrace_task delay(int milliseconds);

    // ---- u_kb -----------------------------------------------------------------------------

    /// u_kb's keypressed: whether a key waits in the buffer.
    [[nodiscard]] bool key_pressed() const noexcept { return m_key; }
    /// u_kb's clearkeybuf: the buffer emptied.
    void clear_keys() noexcept { m_key = false; }
    /// u_kb's waitkey: until a key waits, or, for @p seconds other than 0, until the time of day
    /// in whole seconds passes the one it was called in by @p seconds; then the buffer emptied.
    /// Called in second s, it goes on in retrace 70·(s + seconds + 1), as that second turns,
    /// unless a key comes first: at once for a negative @p seconds.
    retrace_task wait_key(int seconds);

private:
    void keys(const neutrino::input_snapshot& in) final;
    void frame() final;

    retrace_runner m_runner;
    turbo_pascal::random_generator m_random;
    std::uint64_t m_retraces = 0;
    std::uint64_t m_elapsed = 0;             // the retraces since the first run started
    std::uint64_t m_now = 0;                 // the time of day, in retraces since 12:00:00.00
    int m_delayed = 0;                       // the frame's time delays have had, 1000 a frame
    bool m_key = false;                      // the programs only ask whether one waits
};

} // namespace demoscene
