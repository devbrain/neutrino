#pragma once

#include "../../runtime/x86_conversion.hh"
#include "../../screen/screen_effect.hh"

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <cmath>
#include <cstdint>
#include <limits>
#include <source_location>

namespace demoscene {

/**
 * @brief What Pierre-Jean Turpeau's dwitter sample (oldskewlish) gives a dweet, for a port of
 *        one: the dwitter shortcuts, a canvas, 1920 wide unless the dweet sets its width, drawn
 *        on the 320x200 backbuffer, and the dweet's globals.
 *
 * A dweet is a dwitter.net demo of at most 140 characters of JavaScript, its u(t) called with
 * the time in seconds. The sample turns each into C: C, S and T are cos, sin and tan, A, M, N
 * and P fabs, fmod, trunc and pow, all in doubles; R gives a palette index, the low byte of its
 * number; fillRect draws on the backbuffer, scaled by 320 over the canvas's width, a pixel
 * where both sides come below one, else a rectangle at least one pixel each way, clipped short
 * of the last column and row as the framework's DrawRectangle_c clips it. The palette runs
 * from black to white; the backbuffer is cleared before each frame, a frame a retrace of the
 * VGA's 70.
 *
 * The globals are floats, as the sample's, so every double a dweet works out is narrowed as
 * it is stored, and they keep their values from frame to frame; each dweet starts with them 0,
 * the canvas 1920 wide and the fill style 255. The sample converts doubles to ints and to
 * palette bytes as C does; the port gives what the x86 build gives where C leaves it
 * undefined: the number truncated towards 0 where it fits an int, else -2147483648, and that
 * int's low byte. A
 * division by zero, which several dweets make, gives IEEE 754's infinity or no number, as it
 * does in C on x86 and as GCC and Clang define it for C++.
 *
 * The sample's clock runs on from dweet to dweet; here each starts at 0 when it is shown, as
 * the gallery makes each variant afresh.
 */
class dwitter_program : public screen_effect {
    static_assert(std::numeric_limits <float>::is_iec559 && std::numeric_limits <double>::is_iec559,
                  "the dweets divide by zero, as IEEE 754 defines it");

protected:
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

    /// Made by the class at @p made_in (effect_base).
    explicit dwitter_program(std::source_location made_in = std::source_location::current());

    /// The canvas a dweet draws on: its width scales what it draws; its height is not read.
    struct canvas {
        int width = 1920;
        int height = 1080;
    };

    // The dwitter shortcuts, as the sample binds them
    [[nodiscard]] static double A(double value) noexcept { return euler::abs(value); }
    [[nodiscard]] static double C(double value) noexcept { return euler::cos(value); }
    [[nodiscard]] static double S(double value) noexcept { return euler::sin(value); }
    [[nodiscard]] static double T(double value) noexcept { return euler::tan(value); }
    [[nodiscard]] static double N(double value) noexcept { return euler::trunc(value); }
    [[nodiscard]] static double M(double value, double by) noexcept { return std::fmod(value, by); }
    [[nodiscard]] static double P(double value, double by) noexcept { return std::pow(value, by); }
    /// colorIndex: the palette index of @p value, its int's low byte.
    [[nodiscard]] static constexpr std::uint8_t R(double value) noexcept { return to_u8(value); }

    /// C's (int) as the x86 build converts: truncated towards 0, or -2147483648 past an int's
    /// range or for no number.
    [[nodiscard]] static constexpr int to_int(double value) noexcept { return x86_int(value); }
    /// C's conversion to a palette byte as the x86 build makes it: to_int's low byte.
    [[nodiscard]] static constexpr std::uint8_t to_u8(double value) noexcept {
        return static_cast <std::uint8_t>(to_int(value) & 0xFF);
    }

    /// x.fillRect: the canvas's rectangle at (@p left, @p top), @p across by @p down, in the
    /// fill style.
    void fill_rect(float left, float top, float across, float down);

    canvas c;
    std::uint8_t fill_style = 255;          ///< x.fillStyle
    /// arf: the canvas's aspect ratio over the screen's, for the dweets that fill the canvas
    const float arf = (1920.f / 1080.f) / (static_cast <float>(width) / static_cast <float>(height));

    // The sample's globals the dweets use
    float a = 0, b = 0, d = 0, D = 0, e = 0, f = 0, g = 0, h = 0, i = 0, j = 0, k = 0, l = 0, m = 0;
    float n = 0, o = 0, q = 0, r = 0, s = 0, v = 0, w = 0, X = 0, Y = 0, y = 0, z = 0;

private:
    /// The dweet at the time GetTime() * 0.001, on the screen the base cleared, as ClearScreen(0)
    /// clears it.
    void frame() final;
    /// The dweet's u(t), @p t seconds from its start.
    virtual void dweet(float t) = 0;
};

} // namespace demoscene
