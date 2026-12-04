//
// Created by igor on 03/07/2026.
//

#pragma once

#include <concepts>
#include <cstdint>

#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <sdlpp/utility/geometry.hh>
#include <sdlpp/video/renderer.hh>
#include <sdlpp/video/window.hh>

namespace neutrino {
    // Raw SDL objects, under engine-owned names. They are the escape hatch below the
    // engine: drawing straight through the renderer bypasses pixel_snap, the draw-failure counter
    // and everything else the painter adds. Prefer the painter's draw calls (painter.hh); reach
    // for these for genuinely low-level work.
    using renderer = sdlpp::renderer; // sdlpp-ok
    using window = sdlpp::window;     // sdlpp-ok

    /// @brief The active application's renderer, the target every draw call issues to.
    ///        Escape hatch: see the note on @ref renderer.
    NEUTRINO_EXPORT [[nodiscard]] renderer& get_renderer();
    /// @brief The active application's window (the renderer's presentation surface).
    NEUTRINO_EXPORT [[nodiscard]] window& get_window();

    /// @brief Switch the window between fullscreen and windowed, deferred: the toggle is applied
    /// at the start of the next cycle, while events are handled, as scene transitions are. The
    /// resize that follows reaches base_scene::on_resize like any other.
    ///
    /// It flips the state the window is in or is being switched to, so toggles made in one cycle
    /// cancel in pairs, and on window systems that switch asynchronously (Wayland, macOS) a toggle
    /// made before the previous switch completed still reverses it. A switch made by something
    /// else (the window manager, the system) is followed: the next toggle flips it. A failure is
    /// logged when the toggle is applied. Callable from any thread. ENFORCE: an application runs
    /// (from ready() until teardown()).
    NEUTRINO_EXPORT void toggle_fullscreen();
    /// @brief Is the window fullscreen? The window system's answer, now: after toggle_fullscreen()
    /// it changes once the toggle is applied and, on asynchronous window systems, once the switch
    /// completes. Main thread.
    NEUTRINO_EXPORT [[nodiscard]] bool is_fullscreen();

    /// @brief The size of the coordinate space scenes draw in: the logical size
    /// when logical presentation is active, otherwise the drawable's pixel size.
    /// This is what a scene's viewport and camera should use. Derived from the
    /// renderer state every call — never cached, so it cannot drift.
    NEUTRINO_EXPORT [[nodiscard]] dim render_size();

    /// @brief How float render-space coordinates reach SDL. SDL3 draws in floats, so by default
    /// fractions pass straight through: under a scaled presentation they land on distinct physical
    /// pixels (smooth sub-pixel motion and zoom). Integer-scaled pixel art wants every edge on a
    /// whole logical pixel instead -- a sprite at a fractional position with nearest-neighbour
    /// sampling otherwise shows uneven pixel widths ("pixel crawl") while moving slowly.
    enum class pixel_snap : std::uint8_t {
        off,     ///< Faithful floats (default).
        logical, ///< Round positions, edges and sprite extents to whole logical pixels.
    };

    /// @brief Set the snapping policy applied by every draw call. The application sets it from
    /// @c application_config::snap at startup; it may be changed at any time.
    NEUTRINO_EXPORT void set_pixel_snap(pixel_snap mode) noexcept;
    /// @brief The snapping policy currently applied by draw calls.
    NEUTRINO_EXPORT [[nodiscard]] pixel_snap get_pixel_snap() noexcept;

    /// @brief Total draw calls that SDL rejected since startup, plus the painter's render targets
    ///        that could not be made (monotonic). Tests and tools take the difference across a
    ///        span of draws; 0 new failures means everything was submitted.
    NEUTRINO_EXPORT [[nodiscard]] std::uint64_t draw_failure_count() noexcept;

    /// @brief Destroy every texture the texture allocator has pooled for reuse (painter.md §2.14);
    ///        the render targets in use are untouched. Main thread only. ENFORCE: the application
    ///        is ready.
    NEUTRINO_EXPORT void trim_texture_pool();

    /// @brief Map a window point (as delivered in mouse/touch events) into render
    /// coordinates. One call accounts for BOTH the HiDPI scale AND logical-
    /// presentation letterboxing, so all input coordinates must go through it.
    NEUTRINO_EXPORT [[nodiscard]] fpoint to_render_coords(fpoint window_pt);

    /// @brief Inverse of to_render_coords(): map a render point back to a window point.
    NEUTRINO_EXPORT [[nodiscard]] fpoint to_window_coords(fpoint render_pt);

    // The same mapping in the strong spaces of <neutrino/coordinates.hh>. The two spaces differ by
    // the HiDPI scale and the letterbox offset, so passing one where the other belongs is silently
    // wrong on exactly the setups (scaled displays, non-matching aspect ratios) least likely to be
    // the developer's own. Typed, that swap is a compile error and the direction of the mapping is
    // read off the signature.
    //
    // Constrained TEMPLATES, not plain overloads, for the same reason as world::set_velocity: a
    // plain overload differing only in a two-float parameter makes the long-legal
    // `to_render_coords({x, y})` ambiguous, since the braced list initializes point<float> and
    // window_pos equally well. A braced-init-list is a non-deduced context, so a template is not a
    // candidate for it and `{x, y}` keeps selecting the untyped overload exactly as before.

    /// @brief Map a window position into render space. @see to_render_coords(fpoint)
    template<std::same_as <window_pos> P>
    [[nodiscard]] inline render_pos to_render_coords(P p) {
        const auto r = to_render_coords(fpoint{p.x, p.y});
        return render_pos{r.x, r.y};
    }

    /// @brief Map a render position back into window space. @see to_window_coords(fpoint)
    template<std::same_as <render_pos> P>
    [[nodiscard]] inline window_pos to_window_coords(P p) {
        const auto w = to_window_coords(fpoint{p.x, p.y});
        return window_pos{w.x, w.y};
    }
}
