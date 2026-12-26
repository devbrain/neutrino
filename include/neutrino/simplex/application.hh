//
// Created by igor on 18/10/2026.
//

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <memory>
#include <vector>
#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>

namespace neutrino::simplex {
    namespace detail {
        struct application_access;
    }

    /**
     * @brief The colour a drawing call takes: a @ref color, or a number 0-255, an entry of the
     *        palette. A program never names it: it passes `colors::red` or `4`.
     *
     * On a 256-colour screen a number is written as it is and a colour as the nearest palette
     * entry; on a true colour screen a number draws the palette's colour.
     */
    class NEUTRINO_EXPORT screen_color {
        public:
            /// A colour.
            screen_color(const color& c) noexcept; // NOLINT(google-explicit-constructor)
            /// A palette entry. Throws std::invalid_argument outside 0-255.
            screen_color(int index); // NOLINT(google-explicit-constructor)

            /// True for a palette entry.
            [[nodiscard]] bool is_index() const noexcept { return m_index >= 0; }
            /// The palette entry; for a colour, meaningless.
            [[nodiscard]] std::uint8_t index() const noexcept { return static_cast <std::uint8_t>(m_index); }
            /// The colour; for a palette entry, meaningless.
            [[nodiscard]] const color& rgba() const noexcept { return m_color; }

        private:
            color m_color{};
            int m_index = -1;
    };

    /// The colour a pixel takes under set_draw_function(): from its place, the colour drawn
    /// there and the colour under it.
    using draw_function = std::function <color(int x, int y, const color& drawn, const color& under)>;

    /// Include <neutrino/simplex/entry_point.hh> in the main source file and use
    /// SIMPLEX_MAIN(DerivedApplication, width_px, height_px, title[, scale]) to run the app:
    /// it default-constructs the class, then applies the settings with the setters below.
    ///
    /// The program draws on one screen of pixels with the drawing calls below, as a BGI or
    /// DOS VGA program did: 256 colours with the VGA palette, unless set_palette() or
    /// set_true_color() says otherwise. The pixels persist between frames; clear() when
    /// needed. Simplex shows the screen every frame. The engine's own drawing (draw_line,
    /// draw_texture and the rest of neutrino's) is refused inside the callbacks: the calls
    /// here hide them inside the program's class.
    class NEUTRINO_EXPORT application {
        friend struct detail::application_access;

        public:
            application();
            virtual ~application();

            /// The setters are for before startup: the constructor, or SIMPLEX_MAIN, which calls
            /// them after the constructor. A call once startup has begun fails (ENFORCE).

            /// The fixed logical canvas: the screen's size, in pixels. Required: startup fails
            /// without it. Throws std::invalid_argument for a size that is not positive.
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
            /// The palette: @p pal's colours are entries 0 up, and the entries past its end are
            /// black. Default: the standard VGA palette (vga_palette()). On a true colour screen
            /// it gives the colours of the numbers. Throws std::invalid_argument for a palette
            /// that is invalid or has more than 256 colours.
            void set_palette(const palette& pal);
            /// A true colour (RGBA) screen in place of the 256-colour one. Default: off.
            void set_true_color(bool on = true);

            /// The canvas size set_canvas_size() set: {0, 0} until it is set.
            [[nodiscard]] dim canvas_size() const noexcept;
            /// The program's arguments after its name, as given on the command line: from
            /// on_create() on; empty before startup.
            [[nodiscard]] const std::vector <std::string>& arguments() const noexcept;

            /// The drawing calls, the palette and the pixel modes serve from on_create() on,
            /// until on_destroy() returns; ENFORCE outside that. Drawing is clipped to the
            /// screen. A rectangle spans its two corners, as the engine's draw_rect does.

            /// Every pixel @p c, as it is: the pixel modes do not apply. Default: palette entry 0
            /// (black in the VGA palette).
            void clear(screen_color c = 0);
            /// The pixel at (@p x, @p y).
            void draw_point(int x, int y, screen_color c);
            /// The pixel at @p p.
            void draw_point(const point& p, screen_color c);
            /// The colour of the pixel at (@p x, @p y): on a 256-colour screen, its palette
            /// entry's colour as set (a fade_palette() is not in it). Transparent black outside
            /// the screen.
            [[nodiscard]] color get_pixel(int x, int y) const;
            /// The colour of the pixel at @p p. @see get_pixel(int, int) const
            [[nodiscard]] color get_pixel(const point& p) const;
            /// The palette entry of the pixel at (@p x, @p y); 0 outside the screen. ENFORCE: a
            /// 256-colour screen.
            [[nodiscard]] std::uint8_t get_index(int x, int y) const;
            /// The palette entry of the pixel at @p p. @see get_index(int, int) const
            [[nodiscard]] std::uint8_t get_index(const point& p) const;
            /// A line from (@p x1, @p y1) to (@p x2, @p y2).
            void draw_line(int x1, int y1, int x2, int y2, screen_color c);
            /// A line from @p a to @p b.
            void draw_line(const point& a, const point& b, screen_color c);
            /// The outline of the rectangle with corners (@p x1, @p y1) and (@p x2, @p y2).
            void draw_rect(int x1, int y1, int x2, int y2, screen_color c);
            /// The outline of @p r.
            void draw_rect(const rect& r, screen_color c);
            /// The rectangle with corners (@p x1, @p y1) and (@p x2, @p y2), filled.
            void draw_rect_fill(int x1, int y1, int x2, int y2, screen_color c);
            /// @p r, filled.
            void draw_rect_fill(const rect& r, screen_color c);
            /// The outline of the circle at (@p x, @p y) of @p radius.
            void draw_circle(int x, int y, int radius, screen_color c);
            /// The outline of the circle at @p centre of @p radius.
            void draw_circle(const point& centre, int radius, screen_color c);
            /// The circle at (@p x, @p y) of @p radius, filled: the fill covers its outline.
            void draw_circle_fill(int x, int y, int radius, screen_color c);
            /// The circle at @p centre of @p radius, filled.
            void draw_circle_fill(const point& centre, int radius, screen_color c);
            /// The outline of the triangle with corners (@p x1, @p y1), (@p x2, @p y2) and
            /// (@p x3, @p y3).
            void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, screen_color c);
            /// The outline of the triangle @p a, @p b, @p c.
            void draw_triangle(const point& a, const point& b, const point& c, screen_color col);
            /// The triangle with corners (@p x1, @p y1), (@p x2, @p y2) and (@p x3, @p y3),
            /// filled: the fill covers its outline.
            void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, screen_color c);
            /// The triangle @p a, @p b, @p c, filled.
            void draw_triangle_fill(const point& a, const point& b, const point& c, screen_color col);
            /// @p text in the built-in 8x8 font, the CGA's (Code Page 437), its first glyph's
            /// top-left corner at (@p x, @p y), each font pixel a square of @p scale x @p scale
            /// screen pixels. UTF-8; a character the font lacks shows as '?', and '\n' starts a
            /// new line. ENFORCE: @p scale is at least 1.
            void draw_text(int x, int y, std::string_view text, screen_color c, int scale = 1);
            /// @p text at @p p. @see draw_text(int, int, std::string_view, screen_color, int)
            void draw_text(const point& p, std::string_view text, screen_color c, int scale = 1);
            /// @p img with its top-left corner at (@p x, @p y), each pixel drawn in its colour
            /// under the pixel modes, as olcPixelGameEngine's DrawSprite: under the default mode
            /// a translucent pixel is written as it is, so a picture's alpha shows under the
            /// alpha test (olc's MASK) or blend (olc's ALPHA). Its colour key is left out. On a
            /// 256-colour screen an indexed picture whose palette begins the screen's, as it was
            /// at startup or as it is now, keeps its entries, so palette-cycling art cycles
            /// however often it is drawn (only the alpha test and the draw function apply to
            /// them, the function given the alpha as set_draw_alpha() scales it); others take
            /// the nearest entry.
            void draw_image(int x, int y, const image& img);
            /// @p img with its top-left corner at @p p. @see draw_image(int, int, const image&)
            void draw_image(const point& p, const image& img);

            /// The palette at runtime. On a 256-colour screen a change recolours what is on the
            /// screen at the next frame; on a true colour screen it changes what numbers draw.
            /// ENFORCE: @p index and the entries named are 0-255, and @p first is not past
            /// @p last.

            /// Entry @p index becomes @p c.
            void set_palette_color(int index, const color& c);
            /// The colour of entry @p index, as set (a fade_palette() is not in it).
            [[nodiscard]] color get_palette_color(int index) const;
            /// Turns entries @p first to @p last round by @p steps, for colour cycling: 1 moves
            /// the colour of @p first to @p first + 1, and that of @p last to @p first; a
            /// negative @p steps turns the other way.
            void cycle_palette(int first, int last, int steps = 1);
            /// Shows the palette mixed with @p to by @p amount: 0 shows it as set, 255 every entry
            /// @p to. Only what is shown changes: the colours drawn are still matched against
            /// the palette as set, and the palette calls above work on it. ENFORCE: a 256-colour
            /// screen.
            void fade_palette(const color& to, std::uint8_t amount);

            /// olcPixelGameEngine's pixel modes. They apply to the shapes, the text and the
            /// pictures drawn in a colour; a palette entry drawn on a 256-colour screen is
            /// written as it is, clear() fills as it is, and draw_image() says what applies to a
            /// picture's entries.

            /// How a colour drawn mixes with the pixel under it: none (olc's NORMAL, the
            /// default) or blend (olc's ALPHA), add, mul or mod.
            void set_blend_mode(blend_mode mode);
            /// Leave out the pixels of a colour whose alpha is below 255 (olc's MASK).
            void set_alpha_test(bool on);
            /// Scale the alpha of what is drawn by @p alpha out of 255 (olc's SetPixelBlend).
            void set_draw_alpha(std::uint8_t alpha);
            /// Make each pixel drawn the colour @p f makes, in place of the blend mode (olc's
            /// CUSTOM); an empty function returns to the blend mode.
            void set_draw_function(draw_function f);

            /// Runs once, before the first update. False means startup failure.
            virtual bool on_create();
            /// Runs once per frame, as olcPixelGameEngine's OnUserUpdate does, with @p dt the
            /// seconds since the previous frame, as measured: not clamped, so a stall (a dragged
            /// window, a debugger) gives one long frame. @p input is the frame's immutable input
            /// snapshot: an edge (pressed / released) shows in the one frame it happened in;
            /// pointer().render is in screen coordinates. The reference is valid only during
            /// this callback. False requests exit with no further updates.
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
            std::unique_ptr <impl> m_pimpl;
    };
}
