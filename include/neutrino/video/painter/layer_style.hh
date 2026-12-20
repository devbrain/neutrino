//
// Created by igor on 16/11/2026.
//

#pragma once

#include <optional>
#include <vector>
#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/color.hh>
#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    /**
     * @brief A scale factor per axis (render_model.md R43). One @c float scales both axes:
     *        `settings.scale = 2.0f`.
     */
    struct NEUTRINO_EXPORT layer_scale {
        float x{1.0f};
        float y{1.0f};

        /// @brief No scaling.
        constexpr layer_scale() noexcept = default;
        /// @brief @p uniform on both axes. Implicit, so a plain @c float reads as a uniform scale.
        constexpr layer_scale(float uniform) noexcept // NOLINT(google-explicit-constructor)
            : x(uniform), y(uniform) {
        }
        /// @brief @p sx horizontally, @p sy vertically: a TV-off transition collapses @c y to 0.
        constexpr layer_scale(float sx, float sy) noexcept
            : x(sx), y(sy) {
        }

        friend constexpr bool operator==(const layer_scale&, const layer_scale&) noexcept = default;
    };

    /**
     * @brief How a finished layer is drawn when its scene's layers are combined: its style
     *        (painter.md §2.7, R45).
     *
     * Given at declaration as layer_settings::style, changed through base_scene::style_of(id).
     * It is live: change it at any time, and the compositor reads it when it runs, after
     * `render()`. Animating it frame by frame is how a layer fades, shakes or turns; nothing
     * is redrawn into the layer. A scene itself has no style: its picture is copied as it is,
     * with the blend its flags give. The flat settings place the layer as one quad (R43): flipped,
     * then scaled and rotated about the pivot, then moved by the offset. Mesh effects then bend
     * it (painter.md §2.19, R61): with @ref effects, a grid is laid where the flat settings put
     * the layer, the effects run on it in order, and the layer is drawn through it.
     *
     * Positions and sizes are in render units: offset, pivot, destination, and source unless
     * the layer has a size of its own, when source is in its own pixels. Offset, pivot and
     * destination are floats (docs/coordinates.md §4): a layer is placed, moved and animated
     * by fractions of a unit, which the presentation's scale can make whole pixels.
     */
    struct NEUTRINO_EXPORT layer_style {
        /// @brief How the layer combines with what is below; the painter uses the premultiplied
        ///        form of @c blend and @c add (painter.md §2.8).
        blend_mode blend{blend_mode::blend};
        /// @brief 0 (invisible) to 1. Scales colour as well as alpha.
        float      opacity{1.0f};
        /// @brief Multiplies the layer's colour: fade to black, a damage flash, night.
        color      tint{colors::white};
        /// @brief Moves the layer, after scaling and rotation: screen shake. Finite.
        render_delta offset{};
        /// @brief Scales the layer about @ref pivot, per axis. Finite and not negative; 0 hides
        ///        it. Mirroring is @ref flip.
        layer_scale scale{};
        /// @brief Rotates the layer about @ref pivot, clockwise. Finite.
        float      rotation_degrees{0.0f};
        /// @brief The centre of @ref scale and @ref rotation_degrees, from the top-left of the
        ///        rectangle the layer is drawn onto. Unset: that rectangle's centre. Finite.
        std::optional <render_delta> pivot{};
        /// @brief Mirrors the layer horizontally, vertically or both. A diagonal flip is refused
        ///        (render_model.md R35).
        flip_mode  flip{};
        /// @brief Only this part of the layer. In render units for a layer without a size of
        ///        its own, like everything drawn into it; in its own pixels for a layer with one.
        ///        Unset: all of it. ENFORCE when the layer is combined: it has area and lies
        ///        inside the layer; for one without a size of its own, inside the render area
        ///        and on the part of it the target holds (an overscan or an integer scale can
        ///        cut some off).
        std::optional <rect> source{};
        /// @brief Where the layer, or its @ref source part, lands: stretched onto this
        ///        rectangle. Unset: in place — a layer that mirrors the canvas lands on the same
        ///        pixels, and a layer with a size of its own is stretched over the render area.
        ///        Finite; one without area draws nothing.
        std::optional <render_rect> destination{};
        /**
         * @brief Mesh effects (painter.md §2.18), run in order on a grid laid where the flat
         *        settings put the layer; the layer is then drawn through the grid. None: one
         *        quad, as before.
         *
         * The grid's corners start where the flat settings put the layer's points: its
         * @ref source part, on its @ref destination or in place, flipped, scaled and turned
         * about the pivot, moved by the offset; every corner's colour is @ref tint, its alpha
         * @ref opacity. A layer the size of the target, drawn whole in place, is laid over the
         * whole render area, as one with a size of its own is, so the same effect on the same
         * grid moves both alike under any presentation; where an overscan or a smaller target
         * cuts the render area off, it holds nothing, and the cells laid there are not drawn.
         * The effects work as in draw_mesh(): in render units, anchors on the shape's current
         * box. The layer's texture is clamped. Values the scene owns: change them through
         * style_of() in fixed_update(), by setting the list again or through `std::ref` to an
         * effect it keeps. A UI on the layer maps the mouse through the flat settings only.
         * ENFORCE when the layer is combined: no effect is empty; every corner is finite after
         * them.
         */
        std::vector <mesh_effect> effects{};
        /// @brief The cells across and down of @ref effects' grid, 1 to 256 each way. Unset:
        ///        sized from the layer, ceil(9 × sqrt(L / 128)) each way, 9 to 256, L the larger
        ///        side of the rectangle the flat settings give, in render units, so a layer
        ///        turned in 3-D strays under half a render unit, as draw_mesh()'s default does
        ///        for a 128-unit picture: 21 × 21 for a layer 640 units wide. Unused without
        ///        effects, but checked.
        std::optional <grid_size> grid{};
    };
}
