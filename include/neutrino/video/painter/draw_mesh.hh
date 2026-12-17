//
// Created by igor on 15/12/2026.
//

#pragma once

/**
 * @file draw_mesh.hh
 * @brief A picture or a texture drawn through a grid whose corners effects move, recolour or
 *        point elsewhere: a waving flag, a card turning in 3-D, a lens (painter.md §2.18,
 *        render_model.md R60).
 *
 * draw_mesh() lays a grid over a rectangle, calls the effects in order with the whole grid and
 * draws its cells with draw_geometry(); with no effects it draws one copy, as draw_texture()
 * does. Either way the painter's contract applies: the current scene's painter state (blend,
 * clip, target), the pixel_snap policy, draw-failure counting.
 *
 * The scene owns its effects: it keeps them as members, changes their fields in fixed_update()
 * and draws them in render(), so a paused scene's effects stand still. The built-in effects are
 * in mesh_effects.hh.
 */

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/neutrino_export.h>

#include <concepts>
#include <functional>
#include <initializer_list>
#include <optional>
#include <span>

namespace neutrino {
    namespace detail {
        struct mesh_grid_access;
    }

    /// @brief How many cells a mesh has across (@ref cols) and down (@ref rows). The default,
    ///        9 × 9, is the fewest with which a 128-pixel picture, turned in 3-D any way, strays
    ///        under half a pixel from its true projection (painter.md §2.18).
    struct grid_size {
        int cols{9};
        int rows{9};
        [[nodiscard]] friend constexpr bool operator==(grid_size, grid_size) = default;
    };

    /// @brief How one draw_mesh() call draws, besides its rectangle, source and effects.
    struct mesh_params {
        /// The cells across and down, 1 to 256 each. A draw with no effects is one quad: the
        /// grid is unused then, but still checked.
        grid_size grid{};
        /// Every corner's starting colour; it multiplies the source (white shows it as it is).
        color tint{255, 255, 255, 255};
        /// The part of the source shown, in the source's own pixels; unset, all of it.
        std::optional <rect> source{};
        /// What a texture shows where a corner points beyond its edges. A picture always clamps.
        uv_wrap wrap{uv_wrap::clamp};
    };

    /**
     * @brief The grid an effect is given: (cols + 1) × (rows + 1) corners, row by row, each a
     *        @ref vertex -- its position, its colour and the point of the source it shows.
     *
     * An effect may read and change every corner. Neighbouring cells share their corners, so the
     * picture stays in one piece. Effects should multiply colours rather than set them, so the
     * tint and earlier effects stay.
     */
    class NEUTRINO_EXPORT mesh_grid {
        public:
            /// One grid per draw: kept past it, a copy would point at corners that are gone.
            mesh_grid(const mesh_grid&) = delete;
            mesh_grid& operator=(const mesh_grid&) = delete;

            [[nodiscard]] int cols() const noexcept { return m_cols; }
            [[nodiscard]] int rows() const noexcept { return m_rows; }

            /// @brief The corner @p col across (0..cols) and @p row down (0..rows).
            /// @throws when either is out of range.
            [[nodiscard]] vertex& at(int col, int row);
            /// @copydoc at(int, int)
            [[nodiscard]] const vertex& at(int col, int row) const;

            /// @brief Every corner, row by row from the top-left: corner (col, row) is at
            ///        row * (cols + 1) + col.
            [[nodiscard]] std::span <vertex> corners() noexcept { return m_corners; }
            /// @copydoc corners()
            [[nodiscard]] std::span <const vertex> corners() const noexcept { return m_corners; }

            /// @brief Where the corner sits in the grid: 0..1 across and down. It never changes,
            ///        whatever the effects do. @throws when @p col or @p row is out of range.
            [[nodiscard]] uv_pos place(int col, int row) const;

            /// @brief The box around the corners as they are now, after the effects so far.
            [[nodiscard]] render_rect bounds() const noexcept;

        private:
            friend struct detail::mesh_grid_access;

            mesh_grid(int cols, int rows, std::span <vertex> corners) noexcept
                : m_cols(cols), m_rows(rows), m_corners(corners) {
            }

            [[nodiscard]] std::size_t index(int col, int row) const;

            int m_cols;
            int m_rows;
            std::span <vertex> m_corners;
    };

    /// @brief An effect: anything callable with the whole grid -- an object with operator(), a
    ///        plain function, a lambda. Called once per draw, in the order given.
    using mesh_effect = std::function <void(mesh_grid&)>;

    /// @brief An effect made of a rule for one corner, given where it sits in the grid (0..1
    ///        across and down) and the corner to change. @throws when @p rule is empty.
    [[nodiscard]] NEUTRINO_EXPORT mesh_effect per_corner(std::function <void(uv_pos place, vertex& corner)> rule);

    namespace detail {
        NEUTRINO_EXPORT void draw_mesh(const render_rect& dst, atlas_address picture,
                                       std::span <const mesh_effect> effects, const mesh_params& params);
        NEUTRINO_EXPORT void draw_mesh(const render_rect& dst, const texture& source,
                                       std::span <const mesh_effect> effects, const mesh_params& params);
    }

    /**
     * @brief Draw @p picture, a picture of a registered atlas, through a grid laid over @p dst
     *        and changed by @p effects in order.
     *
     * The corners are spread evenly over @p dst; each shows the matching point of the picture
     * (or of @c params.source of it) and has @c params.tint as its colour. After the effects the
     * picture is clamped per pixel, so its neighbours on the atlas page never show: an effect
     * reaching past an edge stretches the edge pixels (a triangle crossing an edge is cut along
     * it first). With no effects the picture, or its part, is one copy, as draw_picture()
     * stretches it.
     *
     * An invalid address (an atlas_id never minted), an empty picture and a @p dst with no area
     * draw nothing and call no effect.
     * @throws when no scene is current, @p dst or its far edges are not finite, the grid is below 1 or above 256
     *         either way, an effect is empty, the atlas is not registered or the index is out of
     *         range, @c params.source is not inside the picture or has no area, or a corner is not
     *         finite after the effects.
     */
    NEUTRINO_EXPORT void draw_mesh(const rect& dst, atlas_address picture, std::span <const mesh_effect> effects,
                                   const mesh_params& params = {});
    /// @copydoc draw_mesh(const rect&, atlas_address, std::span<const mesh_effect>, const mesh_params&)
    NEUTRINO_EXPORT void draw_mesh(const rect& dst, atlas_address picture, std::initializer_list <mesh_effect> effects,
                                   const mesh_params& params = {});

    /**
     * @brief Draw @p source, a texture (a layer's, a canvas, one made with compose()), through a
     *        grid laid over @p dst and changed by @p effects in order.
     *
     * As the picture form, but a corner pointing beyond the texture's edges shows what
     * @c params.wrap says: its edge pixels (clamp) or the texture again (repeat; see
     * draw_geometry() for a renderer that cannot repeat). A premultiplied source's corner
     * colours are premultiplied first.
     * @throws as the picture form, and when @p source is the texture being drawn into or
     *         @c params.wrap is not a uv_wrap.
     */
    NEUTRINO_EXPORT void draw_mesh(const rect& dst, const texture& source, std::span <const mesh_effect> effects,
                                   const mesh_params& params = {});
    /// @copydoc draw_mesh(const rect&, const texture&, std::span<const mesh_effect>, const mesh_params&)
    NEUTRINO_EXPORT void draw_mesh(const rect& dst, const texture& source, std::initializer_list <mesh_effect> effects,
                                   const mesh_params& params = {});

    /// @brief draw_mesh() into render rectangle @p dst.
    template<std::same_as <render_rect> R>
    void draw_mesh(const R& dst, atlas_address picture, std::span <const mesh_effect> effects,
                   const mesh_params& params = {}) {
        detail::draw_mesh(dst, picture, effects, params);
    }

    /// @brief draw_mesh() into render rectangle @p dst.
    template<std::same_as <render_rect> R>
    void draw_mesh(const R& dst, atlas_address picture, std::initializer_list <mesh_effect> effects,
                   const mesh_params& params = {}) {
        detail::draw_mesh(dst, picture, std::span <const mesh_effect>(effects.begin(), effects.size()), params);
    }

    /// @brief draw_mesh() into render rectangle @p dst.
    template<std::same_as <render_rect> R>
    void draw_mesh(const R& dst, const texture& source, std::span <const mesh_effect> effects,
                   const mesh_params& params = {}) {
        detail::draw_mesh(dst, source, effects, params);
    }

    /// @brief draw_mesh() into render rectangle @p dst.
    template<std::same_as <render_rect> R>
    void draw_mesh(const R& dst, const texture& source, std::initializer_list <mesh_effect> effects,
                   const mesh_params& params = {}) {
        detail::draw_mesh(dst, source, std::span <const mesh_effect>(effects.begin(), effects.size()), params);
    }
}
