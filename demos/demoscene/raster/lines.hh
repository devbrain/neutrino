#pragma once

#include "../screen/display.hh"

#include <neutrino/geometry_types.hh>

#include <euler/dda/dda_traits.hh>

#include <cstdint>
#include <span>

/**
 * The four line rules the ports draw by, each the pixels or offsets of one line as an iterator
 * with euler's interface: `for (auto p : ..._pixels(a, b))`, ended by euler::dda::dda_sentinel.
 * The rules disagree with one another and with euler's own line on most lines, so each port keeps
 * its own. After them, RETRO's pixel and line, drawn on its 320x240 screen.
 */
namespace demoscene {

/**
 * @brief RETRO's line walk: the pixels from @p a to @p b, both ends included, whose coordinate
 *        along the longer axis is on a screen of @p width by @p height.
 *
 * Both lengths count both ends, and the shorter axis steps where the error term, the shorter
 * length added each step, reaches the longer. The steps off the screen draw nothing and are not
 * taken: after k steps the error term is k · the shorter length mod the longer, and the other
 * coordinate has stepped k · the shorter over the longer times, so the first step on the screen
 * starts from those. The arithmetic is in 64 bits, where the library's ints overflow for ends
 * 2^30 apart. A pixel's other coordinate may still be off the screen.
 */
class walk_line_iterator : public euler::dda::dda_iterator_base <walk_line_iterator, euler::dda::pixel <int>, int> {
public:
    walk_line_iterator(neutrino::point a, neutrino::point b, int width, int height) noexcept;

    [[nodiscard]] euler::dda::pixel <int> operator*() const noexcept;
    walk_line_iterator& operator++() noexcept;

private:
    bool m_across = true;           // whether x is the longer axis
    long long m_along = 1;          // the longer length, both ends counted
    long long m_other = 1;          // the shorter
    long long m_step_along = 1;
    long long m_step_other = 1;
    long long m_a = 0;              // the coordinate along the longer axis
    long long m_o = 0;              // the other
    long long m_error = 0;
    long long m_k = 0;              // the step
    long long m_last = 0;           // the step after the last on the screen
};

/// The range of walk_line_iterator.
struct walk_line_range {
    neutrino::point a;
    neutrino::point b;
    int width;
    int height;

    [[nodiscard]] walk_line_iterator begin() const noexcept { return {a, b, width, height}; }
    [[nodiscard]] static euler::dda::dda_sentinel end() noexcept { return {}; }
};

/// RETRO's line walk from @p a to @p b on a screen of @p width by @p height.
[[nodiscard]] inline walk_line_range walk_line_pixels(neutrino::point a, neutrino::point b, int width,
                                                      int height) noexcept {
    return {a, b, width, height};
}

/**
 * @brief u_vga's vga_line: the screen offsets y·320 + x it writes from @p a to @p b, in the
 *        routine's 16 bits, so a pixel past the right edge is the next row's left.
 *
 * The routine takes the ends top first. A horizontal or vertical line is its pixels; another
 * gives its first pixel, then steps along its longer axis with an error term: a steep line moves
 * down a row before each pixel, its x stepping after, so it ends a row past its lower end, and a
 * shallow one gives its first pixel twice.
 */
class wrapped_line_iterator : public euler::dda::dda_iterator_base <wrapped_line_iterator, std::uint16_t, int> {
public:
    wrapped_line_iterator(neutrino::point a, neutrino::point b) noexcept;

    [[nodiscard]] std::uint16_t operator*() const noexcept { return m_at; }
    wrapped_line_iterator& operator++() noexcept;

private:
    enum class shape : std::uint8_t { across, down, shallow, steep };

    shape m_shape = shape::across;
    std::uint16_t m_at = 0;         // the offset
    int m_step = 1;                 // x's step: 1 or -1
    int m_dx = 0;
    int m_dy = 0;
    int m_error = 0;
    int m_n = 0;                    // the step along the longer axis
    bool m_first = true;            // at the first pixel a slanted line gives before its steps
};

/// The range of wrapped_line_iterator.
struct wrapped_line_range {
    neutrino::point a;
    neutrino::point b;

    [[nodiscard]] wrapped_line_iterator begin() const noexcept { return {a, b}; }
    [[nodiscard]] static euler::dda::dda_sentinel end() noexcept { return {}; }
};

/// u_vga's line from @p a to @p b, as screen offsets.
[[nodiscard]] inline wrapped_line_range wrapped_line_offsets(neutrino::point a, neutrino::point b) noexcept {
    return {a, b};
}

/**
 * @brief oldskewlish's DrawLine, Zingl's form of Bresenham's: the pixels from @p a to @p b,
 *        both ends included, stepping either axis where twice the error term reaches its
 *        length, ties included.
 */
class bresenham_line_iterator
    : public euler::dda::dda_iterator_base <bresenham_line_iterator, euler::dda::pixel <int>, int> {
public:
    bresenham_line_iterator(neutrino::point a, neutrino::point b) noexcept;

    [[nodiscard]] euler::dda::pixel <int> operator*() const noexcept { return {{m_x, m_y}}; }
    bresenham_line_iterator& operator++() noexcept;

private:
    int m_x;
    int m_y;
    int m_end_x;
    int m_end_y;
    int m_dx;
    int m_dy;
    int m_step_x;
    int m_step_y;
    int m_error;
};

/// The range of bresenham_line_iterator.
struct bresenham_line_range {
    neutrino::point a;
    neutrino::point b;

    [[nodiscard]] bresenham_line_iterator begin() const noexcept { return {a, b}; }
    [[nodiscard]] static euler::dda::dda_sentinel end() noexcept { return {}; }
};

/// oldskewlish's line from @p a to @p b.
[[nodiscard]] inline bresenham_line_range bresenham_line_pixels(neutrino::point a, neutrino::point b) noexcept {
    return {a, b};
}

/**
 * @brief David Dahl's DrawLine (TRNSVECT): the pixels from @p a to @p b, both ends included.
 *
 * Its lengths count one end. It takes one step more than the longer length; each step adds each
 * axis's length to that axis's sum, and an axis moves where its sum passes the longer length,
 * which it then loses. A step that moves neither axis puts out nothing, so the longer axis
 * waits one step at the start, and the shorter moves later than it does in the other rules.
 */
class accumulator_line_iterator
    : public euler::dda::dda_iterator_base <accumulator_line_iterator, euler::dda::pixel <int>, int> {
public:
    accumulator_line_iterator(neutrino::point a, neutrino::point b) noexcept;

    [[nodiscard]] euler::dda::pixel <int> operator*() const noexcept { return {{m_x, m_y}}; }
    accumulator_line_iterator& operator++() noexcept;

private:
    int m_x;
    int m_y;
    int m_length_x;
    int m_length_y;
    int m_longer;
    int m_step_x;
    int m_step_y;
    int m_sum_x = 0;
    int m_sum_y = 0;
    int m_steps = 0;                // the steps taken
};

/// The range of accumulator_line_iterator.
struct accumulator_line_range {
    neutrino::point a;
    neutrino::point b;

    [[nodiscard]] accumulator_line_iterator begin() const noexcept { return {a, b}; }
    [[nodiscard]] static euler::dda::dda_sentinel end() noexcept { return {}; }
};

/// David Dahl's line from @p a to @p b.
[[nodiscard]] inline accumulator_line_range accumulator_line_pixels(neutrino::point a, neutrino::point b) noexcept {
    return {a, b};
}

/// @throws std::invalid_argument, naming @p what, where @p buffer holds fewer than
/// @p buffer_height rows of @p buffer_width pixels, or either is below 0.
void check_screen_buffer(std::span <const std::uint8_t> buffer, int buffer_width, int buffer_height,
                         const char* what);

/// RETRO_PutPixel: @p color on RETRO's 320x240 screen at y · 320 + x, so an x off a row's end lands
/// on the row next to it. Nothing is drawn where y is no row of the 240 or the pixel is outside the
/// buffer, where the library would read or write outside its arrays.
void draw_point_wrapped(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept;

/// RETRO_DrawLine: a line from (x1, y1) to (x2, y2), both ends drawn, each of its pixels on the
/// screen in @p color. It steps along its longer axis, the other stepping where an error term,
/// grown by the shorter's length plus 1 each step, reaches the longer's length plus 1. The
/// screen is @p buffer_width pixels a row and @p buffer_height rows, the library's by default.
/// The steps off the screen along the longer axis are not taken, and the arithmetic is in 64
/// bits, where the library's ints overflow for ends 2^30 apart.
/// @throws std::invalid_argument for a buffer shorter than such a screen.
void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
               int buffer_width = window_320x240.size.width,
               int buffer_height = window_320x240.size.height);

} // namespace demoscene
