//
// Created by igor on 04/07/2026.
//

#pragma once

/**
 * @file geometry_types.hh
 * @brief The engine's geometry vocabulary: integer screen space and float world space.
 *
 * Short aliases for the sdlpp geometry primitives, so code shares one coordinate type set rather
 * than spelling out the sdlpp point/rect templates everywhere. Two spaces live here:
 *   - **integer screen/pixel space** (@ref neutrino::point "point", @ref neutrino::rect "rect",
 *     ...) -- what the renderer draws in;
 *   - **float world space** (@ref neutrino::world_point "world_point") -- what gameplay and physics
 *     use.
 *
 * This header is deliberately LIGHT (two sdlpp geometry headers plus the header-only
 * @c coordinates.hh, nothing else), because the world aliases are needed almost everywhere. They
 * previously lived in @c world/world_common.hh, the tile-world header, which drags in
 * @c \<filesystem>, @c \<map>, @c \<variant>, @c \<vector> and the colour header -- so a consumer
 * needing one float point paid for the whole tile-world vocabulary. @c world_common.hh includes
 * this header, so the names remain visible through it.
 */

#include <sdlpp/utility/geometry.hh>
#include <sdlpp/utility/dimension.hh>

#include <neutrino/coordinates.hh>

namespace neutrino {
    using point = sdlpp::point<int>;    ///< A 2D integer screen-space position (x, y) in pixels. sdlpp-ok
    using line = sdlpp::line<int>;      ///< A segment between two integer screen-space endpoints. sdlpp-ok
    using rect = sdlpp::rect<int>;      ///< An axis-aligned integer rectangle (x, y, w, h) in pixels. sdlpp-ok
    using circle = sdlpp::circle<int>;  ///< A circle with integer centre and radius in pixels. sdlpp-ok
    using dim = sdlpp::size<int>;       ///< An integer size (width, height) in pixels. sdlpp-ok

    /// @brief Pixels taken off each edge of a rectangle: `{.left = 4}` cuts the leftmost four
    ///        columns. quad_params::crop uses it on a picture.
    struct insets {
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;

        friend constexpr bool operator==(const insets&, const insets&) = default;
    };

    /// @brief An untyped 2D float point -- for raw coordinate plumbing (window/render mapping,
    ///        parallax factors) where no strong coordinate type applies.
    using fpoint = sdlpp::point<float>; // sdlpp-ok

    /// @brief A 2D position in world pixels; the floating-point counterpart of @ref point.
    using world_point = sdlpp::point<float>; // sdlpp-ok

    // ---- crossing between the untyped point and the strong gameplay vocabulary ------------------
    // @ref world_point is a bare float pair: it fits a position, an offset or a velocity equally
    // well, which is exactly the confusion <neutrino/coordinates.hh> exists to remove. Gameplay
    // state should hold the typed forms; the untyped point survives at the DRAWING edge, where the
    // renderer wants a plain pair. These named conversions make each such crossing visible instead
    // of letting one implicitly become the other.

    /// @brief A typed gameplay position as an untyped world point -- the draw/render edge.
    [[nodiscard]] constexpr world_point to_world_point(world_pos p) noexcept { return {p.x, p.y}; }
    /// @brief A typed gameplay offset as an untyped world point.
    [[nodiscard]] constexpr world_point to_world_point(world_delta d) noexcept { return {d.x, d.y}; }
    /// @brief An untyped world point read back as a typed gameplay position.
    [[nodiscard]] constexpr world_pos to_world_pos(world_point p) noexcept { return {p.x, p.y}; }

    /// @brief An integer rectangle entering render space: where a
    ///        layer lands (layer_style::destination) built from whole units, such as the rows
    ///        and scroll amounts that also pick its source part. Exact for values up to 2^24,
    ///        far past any screen.
    [[nodiscard]] constexpr render_rect to_render_rect(const rect& r) noexcept {
        return {static_cast <float>(r.x), static_cast <float>(r.y), static_cast <float>(r.w),
                static_cast <float>(r.h)};
    }
}