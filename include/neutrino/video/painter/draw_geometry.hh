//
// Created by igor on 08/12/2026.
//

#pragma once

/**
 * @file draw_geometry.hh
 * @brief Triangles with a colour at each corner, untextured or showing an atlas picture or a
 *        texture (painter.md §2.17, render_model.md R58).
 *
 * The contract of primitives.hh applies: render-space coordinates, the pixel_snap policy,
 * draw-failure counting, and the current scene's painter state (its blend, clip and target).
 *
 * Coordinates are continuous, as for draw_rect_fill(): a pixel is drawn when its centre is
 * inside a triangle, so the corners (x, y), (x + w, y), (x + w, y + h), (x, y + h) cover the
 * pixels of draw_rect_fill(rect{x, y, w, h}). Under pixel_snap::logical every position is
 * rounded to a whole logical pixel first.
 */

#include <neutrino/coordinates.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/neutrino_export.h>

#include <cstdint>
#include <span>

namespace neutrino {
    /// @brief A point of a picture or a texture: 0..1 across its width (@ref u) and its height
    ///        (@ref v), from its top-left.
    struct uv_pos {
        float u{};
        float v{};
        [[nodiscard]] friend constexpr bool operator==(uv_pos, uv_pos) = default;
    };

    /// @brief A corner of a triangle draw_geometry() draws: where it is, its colour, and the point
    ///        of the picture or texture it shows.
    struct vertex {
        /// Render space; a whole number is a pixel's corner.
        render_pos position{};
        /// Untextured, the colour; textured, it multiplies the texture (white shows it as it is).
        /// Interpolated across each triangle.
        neutrino::color color{255, 255, 255, 255};
        /// The point of the picture or texture shown here; unused untextured.
        uv_pos uv{};
    };

    /// @brief What a texture shows beyond its edges, where a uv is outside 0..1.
    enum class uv_wrap : std::uint8_t {
        clamp, ///< its edge pixels, stretched
        repeat ///< the texture again, tiled
    };

    /**
     * @brief Draw untextured triangles, the vertices taken in threes, in their corners'
     *        colours, interpolated; the draw colour is not read. No vertices draw nothing.
     * @throws when the vertex count is not a multiple of three, or a position or uv is not
     *         finite.
     */
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices);

    /**
     * @brief Draw untextured triangles, every three @p indices making one; as the form without
     *        indices otherwise. No indices draw nothing, whatever the vertices: a mesh whose
     *        triangles were all culled draws nothing.
     * @throws when the index count is not a multiple of three, an index is out of range, or a
     *         position or uv is not finite.
     */
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices);

    /**
     * @brief Draw triangles, the vertices taken in threes, showing @p picture, a picture of a
     *        registered atlas: uv 0..1 spans the picture, wherever its atlas put it. Each
     *        vertex's colour multiplies it.
     *
     * An invalid address (an atlas_id never minted) is "no picture" and draws nothing, and so
     * does an empty picture.
     * @throws as the untextured form, and when a uv is outside 0..1 (it would show the picture's
     *         neighbours on its page), the atlas is not registered or the index is out of range.
     */
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices, atlas_address picture);

    /// @brief draw_geometry(vertices, picture) with every three @p indices making a triangle;
    ///        no indices draw nothing.
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices,
                                       atlas_address picture);

    /**
     * @brief Draw triangles, the vertices taken in threes, showing @p source, a texture: a
     *        layer's, a canvas, one of the game's own. uv 0..1 spans the whole texture; beyond
     *        it @p wrap says what is shown. Each vertex's colour multiplies it; on a
     *        premultiplied source (layers, canvases) the colour is premultiplied first.
     *
     * A renderer that cannot repeat a texture whose width or height is not a power of two clamps
     * it along each such side; a draw whose uv leave 0..1 along such a side is logged,
     * rate-limited per call site, and counted in draw_failure_count().
     * @throws as the untextured form, and when @p source is the texture being drawn into or
     *         @p wrap is not a uv_wrap.
     */
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices, const texture& source,
                                       uv_wrap wrap = uv_wrap::clamp);

    /// @brief draw_geometry(vertices, source, wrap) with every three @p indices making a
    ///        triangle; no indices draw nothing.
    NEUTRINO_EXPORT void draw_geometry(std::span <const vertex> vertices, std::span <const int> indices,
                                       const texture& source, uv_wrap wrap = uv_wrap::clamp);
}
