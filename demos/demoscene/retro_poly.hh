#pragma once

#include <cstdint>
#include <span>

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
 * the pixels on the screen are drawn, but the values step across the rest too.
 */
namespace demoscene::retro_poly {

inline constexpr int width = 320;

/// PolygonPoint, with the values the ported fills step along the edges and rows.
struct polygon_point {
    float x = 0;                            ///< on the screen
    float y = 0;
    float c = 0;                            ///< colour, for the Gouraud fill
    float nx = 0;                           ///< normal, for the Phong fill
    float ny = 0;
    float nz = 0;
};

/// LightSourcePoint: the light the Phong fill shades by.
struct light_point {
    float nx = 0;                           ///< its direction
    float ny = 0;
    float nz = 0;
    float nn = 0;                           ///< its length
    int c = 0;                              ///< the darkest colour
    int cintensity = 0;                     ///< how many colours from it up, it included
};

/// RETRO_DrawFlatPolygon: the polygon with corners @p vertices, in @p color.
void draw_flat_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices, std::uint8_t color);

/// RETRO_DrawGouraudPolygon: the polygon with corners @p vertices, their colours stepped along
/// the edges and along each row, the colour truncated at each pixel.
void draw_gouraud_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices);

/// RETRO_DrawPhongPolygon: the polygon with corners @p vertices, their normals stepped along the
/// edges and along each row; each pixel is @p light's c plus its cintensity times the cosine
/// between the pixel's normal and the light, truncated and held to c .. c + cintensity - 1.
void draw_phong_polygon(std::span <std::uint8_t> buffer, std::span <const polygon_point> vertices,
                        const light_point& light);

} // namespace demoscene::retro_poly
