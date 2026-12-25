//
// Created by igor on 18/10/2026.
//

#pragma once

#include <string>
#include <memory>
#include <vector>
#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/text/font.hh>

namespace neutrino::simplex {
    namespace detail {
        struct application_access;
    }

    /// Include <neutrino/simplex/entry_point.hh> in the main source file and use
    /// SIMPLEX_MAIN(DerivedApplication, width_px, height_px, title[, scale]) to run the app:
    /// it default-constructs the class, then applies the settings with the setters below.
    class NEUTRINO_EXPORT application {
        friend struct detail::application_access;
        public:
            application();

            virtual ~application();

            /// The setters are for before startup: the constructor, or SIMPLEX_MAIN, which calls
            /// them after the constructor. A call once startup has begun fails (ENFORCE).

            /// The fixed logical canvas, in pixels. Required: startup fails without it.
            /// Throws std::invalid_argument for a size that is not positive.
            void set_canvas_size(int width_px, int height_px);
            /// The window's title. Default: empty.
            void set_title(std::string title);
            /// The initial window size as a multiple of the canvas size (fractional window
            /// points are truncated). Default: 1. Presentation uses integer scaling.
            /// Throws std::invalid_argument for a scale that is not finite and positive; a
            /// scaled window that does not fit an int, or truncates to nothing, fails startup.
            void set_scale(float scale);
            /// Open the window in fullscreen. Default: windowed. At runtime the window switches
            /// with neutrino::toggle_fullscreen().
            void set_fullscreen(bool fullscreen);
            /// Present in step with the display, so a frame never tears. Default: on.
            void set_vsync(bool vsync);

            /// The canvas size set_canvas_size() set: {0, 0} until it is set.
            [[nodiscard]] dim canvas_size() const noexcept;

            /// The built-in 8x8 font, the CGA's (Code Page 437), for neutrino::draw_text():
            /// `draw_text({16, 140}, "Hello", builtin_font())`. From on_create() on, until
            /// on_destroy() returns; ENFORCE outside that.
            [[nodiscard]] font_id builtin_font() const;

            /// The program's arguments after its name, as given on the command line: from
            /// on_create() on; empty before startup.
            [[nodiscard]] const std::vector <std::string>& arguments() const noexcept;

            /// Runs once with drawing directed to the canvas. False means startup failure.
            virtual bool on_create();
            /// Runs once per frame, as olcPixelGameEngine's OnUserUpdate does, with @p dt the
            /// seconds since the previous frame, as measured: not clamped, so a stall (a dragged
            /// window, a debugger) gives one long frame. @p input is the frame's immutable input
            /// snapshot: an edge (pressed / released) shows in the one frame it happened in.
            /// Input is captured before binding the canvas; pointer().render is in logical
            /// canvas coordinates. The reference is valid only during this callback.
            /// Canvas contents persist; clear explicitly when needed.
            /// False requests exit with no further updates.
            /// An exception stops the application and is reported as a failure.
            virtual bool on_update(float dt, const input_snapshot& input) = 0;
            /// The window's close button, or the system, asks the program to quit: SDL's quit
            /// request, which a SIGINT or a SIGTERM also sends. Return true to quit, false to go
            /// on running, as olcPixelGameEngine's OnUserDestroy does; on_destroy() runs only
            /// once the program ends. Asked between on_create() and the end, not when on_update
            /// returns false. Draw in on_update, not here. Default: true. An exception stops the
            /// application and is reported as a failure.
            virtual bool on_close_requested();
            /// Runs once if on_create was entered, while rendering services are alive.
            /// Exceptions are logged and contained; cleanup is never retried.
            virtual void on_destroy();

        private:
            struct impl;
            std::unique_ptr<impl> m_pimpl;
    };
}
