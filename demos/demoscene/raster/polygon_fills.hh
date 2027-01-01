#pragma once

#include "../screen/display.hh"

#include <euler/coordinates/point2.hh>
#include <euler/vector/vector.hh>

#include <cstdint>
#include <span>
#include <string_view>

/**
 * The polygon fills of Johan Gardhage's RETRO library (retro-demoeffects, retropoly.h) that the
 * ported programs use, on a screen of palette indices 320 a row, as the library's and the VGA's
 * mode 13h are, its rows as many as the buffer holds: 240 for the library's, 200 for the VGA's.
 * The Gouraud fill is the gallery's one for every Gouraud program, RETRO's or not.
 *
 * Each fill scans the polygon's edges into its rows as RETRO_ScanEdge does. An edge, taken top
 * first, gives the rows from its upper end's down to the one before its lower end's, both
 * truncated, its x and its other values stepped each row by their difference over its height
 * (over 1 where it has none). A row keeps the leftmost and the rightmost of what its edges give
 * it, and is filled from its left end to the pixel before its right one, both truncated; only
 * the pixels on the screen are drawn, but the values step across the rest too. A coordinate is
 * truncated as x86 truncates it, the lowest int where it is no number or past an int's range.
 *
 * An edge or a row that starts more than 4096 pixels before the screen, which only a corner by
 * the eye's plane gives, takes the steps before that at once, each value moved by its step
 * times their count; RETRO walks each of them, seconds a frame, and its rows there can differ.
 * The steps past the screen's end, which draw nothing, are not taken.
 */
namespace demoscene::polygon_fills {

inline constexpr int width = window_320x240.size.width;
static_assert(mode_13h.size.width == width, "mode 13h's rows are as wide as the library's");

/// PolygonPoint, with the values the ported fills step along the edges and rows.
struct polygon_point {
    euler::point2f screen{};                ///< on the screen
    float color = 0;                        ///< colour, for the Gouraud fill
    euler::point2f uv{};                    ///< texture coordinates, for the texture fills
    euler::point2f environment{};           ///< environment map coordinates, for its fills
    euler::vec3f normal{};                  ///< for the Phong fill
};

/// LightSourcePoint: the light the Phong fill shades by.
struct light_point {
    euler::vec3f direction{};
    float length = 0;                       ///< the direction's
    int base_color = 0;                     ///< the darkest colour
    int shade_count = 0;                    ///< how many colours from it up, it included
};

/// The size of the library's maps, textures, environment maps and bump maps: 256x256 pixels.
/// @throws std::invalid_argument, its text starting with @p what, for a map of another size.
void check_map_256(std::span <const std::uint8_t> map, std::string_view what);

/// RETRO_DrawFlatPolygon: the polygon with corners @p vertices, in @p color.
void draw_flat_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices, std::uint8_t color);

/// RETRO_DrawTexMapPolygon: the polygon with corners @p vertices filled from the 256x256
/// texture @p texture, its coordinates stepped along the edges and along each row and each held
/// to 0 .. 255, the rest truncated.
/// @throws std::invalid_argument for a texture of other than 256 times 256 pixels.
/// @throws std::out_of_range for a column of no number, whose index RETRO's takes past the
///         texture; a row of no number wraps there to row 0, as it does in RETRO's.
void draw_textured_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                           std::span <const std::uint8_t> texture);

/// The gallery's Gouraud fill with a texture, as u_vga's gouraudtexture colours its pixels: the
/// polygon with corners @p vertices, its texture coordinates and its colour stepped along the
/// edges and along each row, each pixel the texel of the @p texture_width wide @p texture at
/// the coordinates, truncated and held to the texture, plus the colour, truncated, wrapping past
/// 255.
/// @throws std::invalid_argument for a @p texture_width not above 0, or a texture shorter than a
///         row of it.
/// @throws std::out_of_range for a texture coordinate of no number.
void draw_gouraud_textured_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                   std::span <const std::uint8_t> texture, int texture_width);

/// RETRO_DrawGlenzPolygon: @p color added to the pixels of the polygon with corners @p vertices,
/// wrapping past 255.
void draw_glenz_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices, std::uint8_t color);

/// RETRO_DrawGouraudPolygon: the polygon with corners @p vertices, their colours stepped along
/// the edges and along each row, the colour truncated at each pixel.
void draw_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices);

/// RETRO_DrawPhongPolygon: the polygon with corners @p vertices, their normals stepped along the
/// edges and along each row; each pixel is @p light's base_color plus its shade_count times the
/// cosine between the pixel's normal and the light, truncated and held to base_color ..
/// base_color + shade_count - 1.
void draw_phong_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        const light_point& light);

// The shaded texture fills below take a texel, held to 0 .. 127, and a shade to the colour the
// shade table @p shade_table gives for them at texel * 128 + shade; a shade past 127 reads the
// next texel's, as RETRO's does. Their maps are 256x256, their coordinates held to 0 .. 255
// and truncated. Each throws std::invalid_argument for a map of another size, and
// std::out_of_range where a texel and a shade come to an entry before or past the table, or a
// map coordinate of no number to an index outside the map, where RETRO's would read outside
// its arrays; the bump fills draw 0 where the moved environment coordinates are no number.

/// RETRO_DrawTexMapGouraudPolygon: the polygon with corners @p vertices filled from @p texture,
/// its texture coordinates and its colour stepped along the edges and each row, the colour,
/// truncated, the shade.
void draw_textured_shaded_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                  std::span <const std::uint8_t> texture, std::span <const std::uint8_t> shade_table);

/// RETRO_DrawTexMapEnvMapPolygon: the polygon with corners @p vertices filled from @p texture,
/// its texture and environment coordinates stepped along the edges and each row; the shade is
/// @p environment_map's pixel at the environment coordinates, held to 0 .. 127, or @p shade where
/// @p environment_map is empty.
void draw_textured_environment_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                       std::span <const std::uint8_t> texture,
                                       std::span <const std::uint8_t> environment_map,
                                       std::span <const std::uint8_t> shade_table, std::uint8_t shade);

/// RETRO_DrawTexMapEnvMapBumpPolygon: draw_textured_environment_polygon with the environment
/// coordinates moved by @p bump_map's slope at the texture coordinates: the difference of its
/// pixels a step either way along the row, and a step either way down the polygon, a row's
/// difference of texture coordinates over the polygon's height in whole rows (over 1 where it has
/// none). A pixel whose moved coordinates are no number is 0.
void draw_textured_environment_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                            std::span <const std::uint8_t> texture,
                                            std::span <const std::uint8_t> environment_map,
                                            std::span <const std::uint8_t> bump_map,
                                            std::span <const std::uint8_t> shade_table, std::uint8_t shade);

/// RETRO_DrawEnvMapPolygon: the polygon with corners @p vertices filled from the 256x256
/// @p environment_map, its environment coordinates stepped along the edges and each row, held to
/// 0 .. 255 and truncated.
/// @throws std::invalid_argument for a map of other than 256x256 pixels.
/// @throws std::out_of_range for a column of no number, whose index RETRO's takes past the map;
///         a row of no number wraps there to row 0, as it does in RETRO's.
void draw_environment_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                              std::span <const std::uint8_t> environment_map);

/// RETRO_DrawEnvMapBumpPolygon: draw_environment_polygon with the environment coordinates moved by
/// the 256x256 @p bump_map's slope, as draw_textured_environment_bump_polygon moves them; a pixel whose
/// moved coordinates are no number is 0.
/// @throws std::invalid_argument for a map of other than 256x256 pixels.
/// @throws std::out_of_range for a texture column of no number, whose index RETRO's takes outside
///         the bump map.
void draw_environment_bump_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                                   std::span <const std::uint8_t> environment_map,
                                   std::span <const std::uint8_t> bump_map);

} // namespace demoscene::polygon_fills
