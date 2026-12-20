//
// Created by igor on 20/12/2026.
//

#pragma once

#include <string_view>

#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/image/image.hh>

/**
 * @file
 * @brief The application's window, while it runs: fullscreen, size, title and icon.
 *
 * application_config sets the fullscreen state, the size and the title at startup; these
 * change them later, and set the icon. The window itself is the engine's (render_model.md R1,
 * RM12): a game reaches it only through these calls.
 *
 * Each call needs a running application, from ready() until teardown() (ENFORCE), and the
 * main thread, except toggle_fullscreen(), which any thread may call. A change the window
 * system refuses is logged, and the game goes on: a refused title or icon changes nothing it
 * draws. A wrong argument (an empty size or icon) is the game's error and fails ENFORCE.
 */

namespace neutrino {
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
    /// completes. Main thread. ENFORCE: an application runs.
    NEUTRINO_EXPORT [[nodiscard]] bool is_fullscreen();

    /// @brief The size of the window's client area in window coordinates, the unit of
    ///        application_config::width and height. On a high-density display the drawable has
    ///        more pixels than this; render_size() is what scenes draw in. {0, 0}, logged,
    ///        when the window system cannot tell.
    NEUTRINO_EXPORT [[nodiscard]] dim window_size();

    /// @brief The size of the window's drawable in pixels: window_size() times the display's
    ///        density, so larger on a high-density display. What a screenshot holds, or a
    ///        renderer the game drives itself must fill. {0, 0}, logged, when the window
    ///        system cannot tell.
    NEUTRINO_EXPORT [[nodiscard]] dim window_pixel_size();

    /// @brief Ask for a client area of @p size, in window coordinates. A request: some window
    ///        systems apply it later (window_size() changes then), keep the window within the
    ///        desktop, or refuse it, and it does nothing while the window is fullscreen or
    ///        maximized. A size that changes reaches base_scene::on_resize like any other.
    ///        ENFORCE: both sides positive.
    NEUTRINO_EXPORT void set_window_size(dim size);

    /// @brief Set the title bar's text, UTF-8.
    NEUTRINO_EXPORT void set_window_title(std::string_view title);

    /// @brief Set the window's icon. The window system keeps a copy, so @p icon can go
    ///        afterwards. Some have no window icons (Wayland without the toplevel-icon
    ///        protocol, SDL's dummy driver): the refusal is logged. ENFORCE: @p icon holds
    ///        pixels.
    NEUTRINO_EXPORT void set_window_icon(const image& icon);
}
