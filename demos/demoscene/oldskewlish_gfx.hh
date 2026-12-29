#pragma once

#include "screen/screen.hh"

#include <neutrino/video/color.hh>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

/**
 * The drawing of Pierre-Jean Turpeau's oldskewlish framework (x86/draw.h, image.h and extras.h)
 * that the ported samples use, on its backbuffer: 320x200 palette indices, row by row.
 */
namespace demoscene::oldskewlish_gfx {

inline constexpr int width = 320;
inline constexpr int height = 200;

/// The colour 0xRRGGBB names, as SetColorPalette sets an entry from it.
[[nodiscard]] constexpr neutrino::color to_color(std::uint32_t rgb) noexcept {
    return {static_cast <std::uint8_t>(rgb >> 16), static_cast <std::uint8_t>(rgb >> 8),
            static_cast <std::uint8_t>(rgb)};
}

/// IntLerp: @p from + (@p to - @p from)·@p ratio, worked out in floats, its fraction dropped.
[[nodiscard]] int int_lerp(int from, int to, float ratio) noexcept;

/// An image_t: @p w by @p h palette indices, row by row.
struct image {
    int w = 0;
    int h = 0;
    std::vector <std::uint8_t> pixels;
};

/// A v3f colour, each component 0 to 1.
struct color3 {
    float r = 0, g = 0, b = 0;
};

/// DrawImage_c: @p img copied to the backbuffer with its top left corner at (x, y), clipped
/// to the screen.
void draw_image(std::span <std::uint8_t> buffer, const image& img, int x, int y);

/// DrawSprite_c: @p sprite drawn on the backbuffer with its top left corner at (x, y), clipped
/// to the screen, its pixels of 0 leaving the backbuffer as it is, as its mask does.
void draw_sprite(std::span <std::uint8_t> buffer, const image& sprite, int x, int y);

/// AdditiveDrawImage_c: @p sprite added to the backbuffer with its top left corner at (x, y),
/// each sum held to @p clamp_color, clipped to the screen.
void add_image(std::span <std::uint8_t> buffer, const image& sprite, int x, int y, std::uint8_t clamp_color);

/// DrawCircle: a disc of @p radius about (xc, yc) in @p color, its rows clipped to the screen,
/// by Bresenham's steps. Its middle row is drawn only on rows 1 to 199, as the framework draws it.
void draw_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color);

/// AddCircle: draw_circle's rows with @p color added to each pixel, each sum held to
/// @p clamp_color.
void add_circle(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color,
                std::uint8_t clamp_color);

/// DrawCircleOutline: the pixels of a circle of @p radius about (xc, yc) in @p color, those on
/// the screen, by Bresenham's steps.
void draw_circle_outline(std::span <std::uint8_t> buffer, int xc, int yc, int radius, std::uint8_t color);

/**
 * GenerateQuadraticSprite: a @p w by @p h sprite, @p color_range at its middle falling as the
 * distance r from it to 0 at the nearer edge: color_range·(1 - r / min(w, h)·2), held to 0 to
 * @p color_range. Within @p spot_radius it is @p color_range; over the @p smoothing_size after
 * it, the fall starts from the framework's lerp.
 */
[[nodiscard]] image quadratic_sprite(int w, int h, std::uint8_t color_range, int spot_radius, int smoothing_size);

/**
 * LightingGradientPalette: entries @p from_index to @p to_index lit as by a light: at t, 0 to 1
 * over them (0 for one entry), d = sin(t·π/2), and the colour is ambient + diffuse·d +
 * specular·d^shininess, each component held to 1, scaled to 255 and its fraction dropped; one
 * below 0 wraps to the top, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> lighting_gradient(int from_index, int to_index, color3 ambient,
                                                              color3 diffuse, color3 specular, float shininess);

/**
 * TrigonometricGradientPalette: entries @p from_index to @p to_index from cosines: at t, 0 to 1
 * over them (0 for one entry), each component is 255·(bias + scale·cos(2π·(oscillations·t +
 * phase))), from @p params' bias, scale, oscillations and phase, its fraction dropped; one
 * outside 0 to 255 wraps, as the original's conversion did on x86. The colours from
 * @p from_index on.
 */
[[nodiscard]] std::vector <neutrino::color> trigonometric_gradient(int from_index, int to_index,
                                                                   const std::array <color3, 4>& params);

/**
 * LinearGradientPalette: entries @p from_index to @p to_index from @p from_rgb to @p to_rgb,
 * 0xRRGGBB, the two ends swapped where @p to_index is the lower. Each component of entry i is
 * int_lerp(from, to, r), r = (i - from_index)·(1 / (to_index - from_index)) in floats. The
 * colours from the lower index on; none where an index is outside 0 to 255 or the two are the
 * same, as the framework then leaves the palette as it is.
 */
[[nodiscard]] std::vector <neutrino::color> linear_gradient(int from_index, std::uint32_t from_rgb, int to_index,
                                                            std::uint32_t to_rgb);

/// A palette of the framework's 256 colours.
using palette = std::array <neutrino::color, 256>;

/**
 * FadePalette: each of the 256 colours @p factor of the way from @p from's to @p to's, each
 * component int_lerp(from, to, factor) kept to its low 8 bits, as the framework's conversion
 * keeps them.
 */
[[nodiscard]] palette fade_palette_lerp(const palette& from, const palette& to, float factor);

/**
 * The framework's timeline: the milliseconds since it started, which a jump sets back.
 *
 * Each frame calls update() first, then asks it what the time is for, in the order the sample
 * did.
 */
class timeline {
public:
    /// UpdateTimelineTime: the time @p system_time milliseconds of the program give. The first
    /// update, and the first after a jump, is at the timeline's start: time 0, or the time the
    /// jump went back to.
    void update(std::uint32_t system_time) noexcept;
    /// The time, in milliseconds.
    [[nodiscard]] std::int32_t now() const noexcept { return m_now; }
    /// ExecuteActionOnTime's test: whether the last update took the time from before @p at to
    /// @p at or past it, both read as unsigned.
    [[nodiscard]] bool reached(std::uint32_t at) const noexcept;
    /// How far the time is into the @p duration milliseconds from @p start: 0 to 1, and none
    /// before @p start or past its end. @throws std::invalid_argument for a @p duration of 0.
    [[nodiscard]] std::optional <float> progress(std::uint32_t start, std::uint32_t duration) const;
    /// JumpTimelineTo(@p to, @p at): once the time is @p at or past it, the next update starts
    /// the timeline again at @p to.
    void jump(std::int32_t to, std::int32_t at) noexcept;

private:
    std::int32_t m_start = -1;              // -1 for a start still to come
    std::int32_t m_shift = 0;               // the time the next start is at
    std::int32_t m_now = 0;
    std::int32_t m_previous = 0;
};

/// FadePaletteTime: while @p time is in the @p duration milliseconds from @p start, @p s's
/// palette fade_palette_lerp() of the way from @p from to @p to that it is through them.
/// @throws std::invalid_argument for a @p duration of 0.
void fade_palette_time(screen& s, const timeline& time, std::uint32_t start, std::uint32_t duration,
                       const palette& from, const palette& to);

} // namespace demoscene::oldskewlish_gfx
