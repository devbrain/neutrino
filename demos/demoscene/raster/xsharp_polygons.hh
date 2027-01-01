#pragma once

#include "../geometry/xsharp_object.hh"
#include "../screen/xsharp_color.hh"

#include <neutrino/geometry_types.hh>

#include <array>
#include <cstdint>
#include <span>

/**
 * The fills of Michael Abrash's X-Sharp (FILLCNVX.C, SCAN.ASM, DRAW.ASM, DRAWTEXP.C, DRAWTEX.ASM
 * and FILLRECT.ASM), and its drawing of an object's faces with them (DRAWPOBJ.C), on a page of
 * mode X's 320x240, 320 pixels a row, clipped to it. A corner's coordinates are the 16-bit ints
 * the library keeps them in.
 */
namespace demoscene {

/// The page the fills draw on: 320x240.
inline constexpr neutrino::dim xsharp_page{320, 240};

/// A rectangle as X-Sharp's Rect: its left and top columns and rows, and those past its right
/// and bottom. It starts as the library resets an object's erase rectangle: empty.
struct xsharp_rect {
    int left = 0x7fff;
    int top = 0x7fff;
    int right = 0;
    int bottom = 0;
};

/// A texture X-Sharp maps onto a face: its bytes, a row of @p width after another.
struct xsharp_texture {
    std::span <const std::uint8_t> pixels;
    int width = 0;
};

/// FillRectangleX: the pixels of @p page from @p r's left to before its right, from its top to
/// before its bottom, in @p color; none where right is not past left or bottom past top. The
/// rectangle is held to the page, where FillRectangleX held nothing: its callers held it.
/// @throws std::invalid_argument for a page under 320x240.
void fill_xsharp_rectangle(std::span <std::uint8_t> page, const xsharp_rect& r, std::uint8_t color);

/**
 * @brief FillConvexPolygon: the convex polygon with @p corners filled in @p color.
 *
 * The left edge runs from the top corners' leftmost through the corners to the bottom one, the
 * first found of those as low; the right edge the other way round, its x one less. Each of an
 * edge's sides, walked top down, gives the x of each row from its upper end's down to the one
 * before its lower end's, stepped as Bresenham steps, one more in x each time the error term
 * passes 0; a side not running down gives none, and below a pointed top its first row is
 * skipped. A row is filled from its left edge's x to its right edge's, each held to the page; the
 * rows are the polygon's from its top, or the one below a pointed top, to the one before its
 * bottom, held to the page. On a polygon not convex a side may give rows past the polygon's
 * last; they are left out, where the library stored them past its buffer.
 *
 * @throws std::invalid_argument for a page under 320x240.
 */
void fill_xsharp_polygon(std::span <std::uint8_t> page, std::span <const neutrino::point> corners,
                         std::uint8_t color);

/**
 * @brief DrawTexturedPolygon: the convex polygon with @p corners, clockwise on the screen, filled
 *        from @p texture, @p texture_corners the corners' places in it.
 *
 * The left edge runs back through the corners from the first of the highest, the right edge on
 * from it, each to the first of the lowest; each side, a row at a time, steps x as Bresenham
 * steps and the texture's place by the side's change in it over its rows, in 16.16, rounded
 * toward 0. Each row from the top down to the one before the bottom, those above the page left
 * out, is drawn from its left edge's x to before its right edge's, held to the page: the
 * texture's place steps by its change along the row over the row's width, rounded toward 0,
 * from half a step in, and each pixel takes the texel at its place rounded. The polygon ends at
 * the page's bottom. A texel outside the texture's bytes, which texture corners past the texture
 * or a polygon not convex give, leaves its pixel as it is, where the library read whatever its
 * memory held there.
 *
 * @throws std::invalid_argument for a page under 320x240, or fewer texture corners than
 *         corners.
 */
void draw_xsharp_textured_polygon(std::span <std::uint8_t> page, std::span <const neutrino::point> corners,
                                  std::span <const neutrino::point> texture_corners, const xsharp_texture& texture);

/// How a face is drawn, Face's ShadingType and what it draws with: unshaded in its colour index,
/// mapped with its texture, or in its colour lit by the ambient light, the spotlights or both.
struct xsharp_face_paint {
    bool ambient = false;                               ///< AMBIENT_SHADING
    bool diffuse = false;                               ///< DIFFUSE_SHADING
    bool textured = false;                              ///< TEXTURE_MAPPED_SHADING, before the others
    std::uint8_t color_index = 0;                       ///< ColorIndex: an unshaded face's colour
    xsharp_color color{};                               ///< FullColor: a lit face's colour
    xsharp_texture texture{};                           ///< TexMap: a textured face's
    std::array <neutrino::point, 4> texture_corners{};  ///< TexVerts: its corners' places in the texture
};

/**
 * @brief DrawPObject: the faces of @p object turned to the viewer, each as its paint in @p paints
 *        says, as last projected (transform_and_project_xsharp_object()).
 *
 * A face is drawn where its corners run clockwise on the screen: the cross product of its edges
 * from its first corner to its second and to its last, each difference in 16 bits, is past 0.
 * Each face drawn widens @p erase to hold its corners, held to the page. A face unshaded is
 * filled in its colour index and a textured one mapped with its texture
 * (draw_xsharp_textured_polygon()); any other is filled in its colour times its light
 * (xsharp_lit()) as xsharp_color_index() gives it. Its light is the ambient light where the face
 * takes it and @p lights has it on, plus, where the face takes the spotlights, each one on's
 * strength times its cosine with the face's unit normal, where that is past 0: the dot product of
 * xsharp_spotlight's towards and the normal, each product fixed_multiply_rounded().
 *
 * @throws std::invalid_argument for a page under 320x240, fewer paints than faces, or a face
 *         without 3 or 4 corners.
 * @throws std::out_of_range for a face's corner or its normal's end past the vertices as last
 *         projected, which an object never projected has none of. A face that throws does so
 *         once the faces before it are drawn.
 */
void draw_xsharp_object(std::span <std::uint8_t> page, const xsharp_object& object,
                        std::span <const xsharp_face_paint> paints, const xsharp_lights& lights, xsharp_rect& erase);

} // namespace demoscene
