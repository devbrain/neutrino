//
// Created by igor on 26/12/2026.
//

#pragma once

/**
 * @file canvas.hh
 * @brief A picture the program draws pixel by pixel on the CPU, and presents on the GPU.
 */

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string_view>
#include <type_traits>

#include <neutrino/neutrino_export.h>
#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/canvas/pixel_color.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/with_blocks.hh>

namespace neutrino {
    namespace detail {
        class canvas_core;
        struct canvas_access;
    }

    template <image_kind K>
    class canvas;

    /**
     * @brief Write access to a canvas's pixels, row by row, for loops that set every pixel
     *        themselves. Returned by canvas::lock(), or named by WITH_PIXELS.
     *
     * A row of an indexed canvas holds palette entries, a byte each; a row of an RGBA canvas
     * holds 32-bit RGBA8888 values (to_rgba32()), as a streaming texture's lock gives. Rows
     * may be padded: index through row(). What is written shows at the next present() after
     * the lock ends; present() refuses a canvas whose pixels are locked. The lock keeps the
     * pixels it writes alive: a canvas destroyed or assigned meanwhile leaves it writing to
     * pixels no canvas shows any more. Move-only.
     */
    template <image_kind K>
    class canvas_lock {
        public:
            /// What a row holds: a palette entry, or an RGBA8888 value.
            using pixel = std::conditional_t <K == image_kind::indexed, std::uint8_t, std::uint32_t>;

            canvas_lock(canvas_lock&& other) noexcept;
            canvas_lock& operator=(canvas_lock&&) = delete;
            canvas_lock(const canvas_lock&) = delete;
            canvas_lock& operator=(const canvas_lock&) = delete;
            ~canvas_lock();

            /// The pixels of row @p y, width() of them. Unchecked: @p y is 0 to height() - 1.
            [[nodiscard]] std::span <pixel> row(int y) const noexcept {
                auto* first = reinterpret_cast <pixel*>(m_pixels + static_cast <std::ptrdiff_t>(y) * m_pitch);
                return {first, static_cast <std::size_t>(m_width)};
            }

            [[nodiscard]] int width() const noexcept { return m_width; }
            [[nodiscard]] int height() const noexcept { return m_height; }

        private:
            friend class canvas <K>;

            canvas_lock(std::shared_ptr <detail::canvas_core> core, std::byte* pixels, std::ptrdiff_t pitch,
                        int width, int height) noexcept;

            std::shared_ptr <detail::canvas_core> m_core;
            std::byte* m_pixels;
            std::ptrdiff_t m_pitch;
            int m_width;
            int m_height;
    };

    /**
     * @brief While alive, the painter's calls draw into a canvas, on the CPU; when it ends, the
     *        target bound before takes them again. Returned by canvas::bind(), or held by
     *        WITH_TARGET.
     *
     * Movable, so a binding can span separate calls, as a renderer_target_scope can. Scopes end
     * in the reverse order of their creation, and before the application quits. A scope
     * assigned one begun inside it takes over that one's canvas: after `s = other.bind()` the
     * draws land in @c other, and ending @c s binds what was bound before @c s began. It keeps
     * the pixels it draws into alive, as a lock does.
     */
    class NEUTRINO_EXPORT canvas_target_scope {
        public:
            canvas_target_scope(canvas_target_scope&& other) noexcept;
            /// Ends this scope, then takes @p other's place; when @p other began inside this
            /// scope, takes over its canvas instead, still to bind what was bound before this
            /// scope began.
            canvas_target_scope& operator=(canvas_target_scope&& other) noexcept;
            canvas_target_scope(const canvas_target_scope&) = delete;
            canvas_target_scope& operator=(const canvas_target_scope&) = delete;
            ~canvas_target_scope();

            /// @brief Bind the previous target again now (idempotent).
            void end() noexcept;

        private:
            template <image_kind>
            friend class canvas;

            explicit canvas_target_scope(std::shared_ptr <detail::canvas_core> core);

            /// Null once the scope ended or was moved from.
            std::shared_ptr <detail::canvas_core> m_core;
            /// The target bound before: put back when the scope ends.
            detail::target_state m_before;
    };

    /**
     * @brief A picture of pixels on the CPU: the program draws on it with its members, in call
     *        order, and the pixels stay until it changes them. present() shows it on the GPU
     *        target bound now.
     *
     * Indexed (`indexed_canvas`): a byte for each pixel, an entry of its palette of 256
     * colours, as a VGA program drew; a palette change recolours what is drawn with no redraw.
     * RGBA (`rgba_canvas`): a colour for each pixel. Its drawing calls take a @ref pixel_color
     * on an indexed canvas, a number or a colour, and a colour on an RGBA one: the palette
     * calls and get_index() exist only on an indexed canvas.
     *
     * The members draw at any time, clipped to the canvas, under its pixel modes (as
     * olcPixelGameEngine's). A rectangle given by two corners, in either order, runs from the
     * smaller up to the larger, the larger's own column and row left out, as the engine's
     * draw_rect does; float positions round to the nearest pixel; a shape's fill covers its
     * outline.
     * fill_polygon() is the painter's continuous fill instead: its corners are positions, not
     * pixels, and its outline is not part of it.
     * The painter's own calls draw on it too, inside WITH_TARGET(canvas) (bind()).
     * The pixels reach the GPU at present(), when they were drawn on, cleared or locked since
     * the last present(); after a render device reset they are uploaded again. Move-only;
     * main thread only. Every call throws what SDL refuses.
     */
    template <image_kind K>
    class canvas {
        friend struct detail::canvas_access;

        public:
            static constexpr image_kind kind = K;
            /// What its drawing calls take: a @ref pixel_color on an indexed canvas, a colour on
            /// an RGBA one.
            using color_type = std::conditional_t <K == image_kind::indexed, pixel_color, color>;

            /// @brief An RGBA canvas of @p size, opaque black. Throws std::invalid_argument for a
            ///        size that is not positive. @p where names the call in the message of a
            ///        texture a render reset could not make again.
            [[nodiscard]] static canvas create(dim size, std::source_location where = std::source_location::current())
                requires (K == image_kind::rgba);
            /// @brief An indexed canvas of @p size with the standard VGA palette (vga_palette()),
            ///        every pixel entry 0. Throws std::invalid_argument for a size that is not
            ///        positive.
            [[nodiscard]] static canvas create(dim size, std::source_location where = std::source_location::current())
                requires (K == image_kind::indexed);
            /// @brief An indexed canvas of @p size, every pixel entry 0: @p pal's colours are
            ///        entries 0 up, and the entries past its end are black. Throws
            ///        std::invalid_argument for a size that is not positive, and for a palette
            ///        that is invalid, empty or has more than 256 colours.
            [[nodiscard]] static canvas create(dim size, const palette& pal,
                                               std::source_location where = std::source_location::current())
                requires (K == image_kind::indexed);

            canvas(canvas&& other) noexcept;
            canvas& operator=(canvas&& other) noexcept;
            canvas(const canvas&) = delete;
            canvas& operator=(const canvas&) = delete;
            ~canvas();

            /// The calls below fail ENFORCE on a canvas moved from.

            [[nodiscard]] dim size() const;

            // ---- drawing ---------------------------------------------------------------------

            /// Every pixel @p c, as it is: the pixel modes do not apply. clear() is entry 0 on an
            /// indexed canvas, opaque black on an RGBA one.
            void clear();
            void clear(color_type c);
            /// The pixel at (@p x, @p y).
            void draw_point(int x, int y, color_type c);
            /// The pixel at @p p.
            void draw_point(const point& p, color_type c);
            /// The colour of the pixel at (@p x, @p y): on an indexed canvas, its entry's colour
            /// as set (a fade_palette() is not in it). Transparent black outside the canvas.
            [[nodiscard]] color get_pixel(int x, int y) const;
            /// The colour of the pixel at @p p. @see get_pixel(int, int) const
            [[nodiscard]] color get_pixel(const point& p) const;
            /// The palette entry of the pixel at (@p x, @p y); 0 outside the canvas.
            [[nodiscard]] std::uint8_t get_index(int x, int y) const requires (K == image_kind::indexed);
            /// The palette entry of the pixel at @p p. @see get_index(int, int) const
            [[nodiscard]] std::uint8_t get_index(const point& p) const requires (K == image_kind::indexed);

            /// A line from (@p x1, @p y1) to (@p x2, @p y2).
            void draw_line(int x1, int y1, int x2, int y2, color_type c);
            /// A line from @p a to @p b.
            void draw_line(const point& a, const point& b, color_type c);
            /// The line @p l.
            void draw_line(const line& l, color_type c);
            /// An anti-aliased line from (@p x1, @p y1) to (@p x2, @p y2): each step along it
            /// covers the two pixels nearest it by how near each is. A colour's pixels are
            /// blended with what is under them by that cover (on an indexed canvas, stored as
            /// the nearest entries); a palette entry is written where a pixel is covered at least
            /// half.
            void draw_line_aa(int x1, int y1, int x2, int y2, color_type c);
            /// An anti-aliased line from @p a to @p b.
            void draw_line_aa(const point& a, const point& b, color_type c);
            /// The anti-aliased line @p l.
            void draw_line_aa(const line& l, color_type c);
            /// A line @p w pixels wide from (@p x1, @p y1) to (@p x2, @p y2), with round ends.
            void draw_line_thick(int x1, int y1, int x2, int y2, float w, color_type c);
            /// A line @p w pixels wide from @p a to @p b, with round ends.
            void draw_line_thick(const point& a, const point& b, float w, color_type c);
            /// The line @p l, @p w pixels wide, with round ends.
            void draw_line_thick(const line& l, float w, color_type c);
            /// A line from @p a to @p b in dashes @p dash pixels long, @p gap pixels apart.
            void draw_line_dashed(const point& a, const point& b, int dash, int gap, color_type c);
            /// The line @p l in dashes @p dash pixels long, @p gap pixels apart.
            void draw_line_dashed(const line& l, int dash, int gap, color_type c);
            /// A line from @p a to @p b of dots @p spacing pixels apart.
            void draw_line_dotted(const point& a, const point& b, int spacing, color_type c);
            /// The line @p l of dots @p spacing pixels apart.
            void draw_line_dotted(const line& l, int spacing, color_type c);
            /// A line from @p from to @p to with an arrowhead at @p to, its sides @p head_size
            /// pixels long at @p head_angle degrees to the line.
            void draw_arrow(const point& from, const point& to, int head_size, float head_angle, color_type c);
            /// As above, its lines @p thickness pixels wide.
            void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                            color_type c);
            /// The line @p l with an arrowhead at its end.
            void draw_arrow(const line& l, int head_size, float head_angle, color_type c);
            /// As above, its lines @p thickness pixels wide.
            void draw_arrow(const line& l, int head_size, float head_angle, float thickness, color_type c);
            /// An X of two lines @p size pixels across, centred on @p centre.
            void draw_cross(const point& centre, int size, color_type c);
            /// As above, its lines @p thickness pixels wide.
            void draw_cross(const point& centre, int size, float thickness, color_type c);
            /// The lines from each of @p points to the next, and from the last to the first when
            /// @p shape is closed::yes. Fewer than two points draw nothing. A curve or an
            /// ellipse is drawn through the painter's points: `draw_polyline(cubic_bezier(...), c)`.
            void draw_polyline(std::span <const point> points, color_type c, closed shape = closed::no);
            /// draw_polyline() through render positions, each rounded to the nearest pixel.
            void draw_polyline(std::span <const render_pos> points, color_type c, closed shape = closed::no);
            /// The polygon @p points, filled as the painter's fill_polygon() fills it with pixel
            /// snapping off, the default (pixel_snap::logical rounds the painter's corners, not
            /// these): a point is a position, not a pixel, and the pixels whose centres lie inside
            /// are drawn, so a rectangle's corners fill what draw_rect_fill() fills; a centre on an
            /// edge is inside where the polygon lies to the right of the edge, or below it on a
            /// level edge, so polygons that share an edge share no pixel. Either winding. Points in
            /// a row closer than a thousandth of a pixel count once, as does a last point that
            /// close to the first; fewer than three points, or all on one line, draw nothing. An
            /// ellipse or a closed curve is filled through the painter's points:
            /// `fill_polygon(ellipse(...), c)`. Throws when a point is not finite, or when the
            /// polygon is not simple: an edge crosses or touches another.
            void fill_polygon(std::span <const point> points, color_type c);
            /// fill_polygon() at render positions, where they are: (0.5, 0.5) is pixel (0, 0)'s
            /// centre. A GPU first rounds the corners to its own fine grid, commonly a 256th of a
            /// pixel, so a centre that near an edge may come out either way there; corners on
            /// whole, half or quarter pixels fill the same pixels on both.
            void fill_polygon(std::span <const render_pos> points, color_type c);

            /// The outline of the rectangle with corners (@p x1, @p y1) and (@p x2, @p y2).
            void draw_rect(int x1, int y1, int x2, int y2, color_type c);
            /// The outline of @p r.
            void draw_rect(const rect& r, color_type c);
            /// The rectangle with corners (@p x1, @p y1) and (@p x2, @p y2), filled.
            void draw_rect_fill(int x1, int y1, int x2, int y2, color_type c);
            /// @p r, filled.
            void draw_rect_fill(const rect& r, color_type c);
            /// The outline of the circle at (@p x, @p y) of @p radius.
            void draw_circle(int x, int y, int radius, color_type c);
            /// The outline of the circle at @p centre of @p radius.
            void draw_circle(const point& centre, int radius, color_type c);
            /// The outline of @p shape.
            void draw_circle(const circle& shape, color_type c);
            /// The circle at (@p x, @p y) of @p radius, filled.
            void draw_circle_fill(int x, int y, int radius, color_type c);
            /// The circle at @p centre of @p radius, filled.
            void draw_circle_fill(const point& centre, int radius, color_type c);
            /// @p shape, filled.
            void draw_circle_fill(const circle& shape, color_type c);
            /// The outline of the triangle with corners (@p x1, @p y1), (@p x2, @p y2) and
            /// (@p x3, @p y3).
            void draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, color_type c);
            /// The outline of the triangle @p a, @p b, @p c.
            void draw_triangle(const point& a, const point& b, const point& c, color_type col);
            /// The triangle with corners (@p x1, @p y1), (@p x2, @p y2) and (@p x3, @p y3), filled.
            void draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, color_type c);
            /// The triangle @p a, @p b, @p c, filled.
            void draw_triangle_fill(const point& a, const point& b, const point& c, color_type col);

            /// @p text in the built-in 8x8 font, the CGA's (Code Page 437), its first glyph's
            /// top-left corner at (@p x, @p y), each font pixel a square of @p scale x @p scale
            /// pixels. UTF-8; a character the font lacks shows as '?', and '\n' starts a new
            /// line. ENFORCE: @p scale is at least 1.
            void draw_text(int x, int y, std::string_view text, color_type c, int scale = 1);
            /// @p text at @p p. @see draw_text(int, int, std::string_view, color_type, int)
            void draw_text(const point& p, std::string_view text, color_type c, int scale = 1);
            /// @p img with its top-left corner at (@p x, @p y), each pixel drawn in its colour
            /// under the pixel modes, as olcPixelGameEngine's DrawSprite: under the default mode
            /// a translucent pixel is written as it is, so a picture's alpha shows under the
            /// alpha test (olc's MASK) or blend (olc's ALPHA). Its colour key is left out. On an
            /// indexed canvas, an indexed picture whose palette begins the canvas's, as create()
            /// or set_palette() set it or as it is now, keeps its entries, so palette-cycling art
            /// cycles however often it is drawn (only the alpha test and the draw function apply
            /// to them, the function given the alpha as set_draw_alpha() scales it); others take
            /// the nearest entry.
            void draw_image(int x, int y, const image& img);
            /// @p img with its top-left corner at @p p. @see draw_image(int, int, const image&)
            void draw_image(const point& p, const image& img);

            // ---- the palette (indexed) ---------------------------------------------------------

            /// A change recolours what is on the canvas at the next present(), with no upload.
            /// ENFORCE: @p index and the entries named are 0-255, and @p first is not past @p last.

            /// @p pal's colours become entries 0 up, and the entries past its end black. Throws
            /// std::invalid_argument for a palette that is invalid, empty or has more than 256
            /// colours.
            void set_palette(const palette& pal) requires (K == image_kind::indexed);
            /// Entry @p index becomes @p c.
            void set_palette_color(int index, const color& c) requires (K == image_kind::indexed);
            /// The colour of entry @p index, as set (a fade_palette() is not in it).
            [[nodiscard]] color get_palette_color(int index) const requires (K == image_kind::indexed);
            /// Turns entries @p first to @p last round by @p steps, for colour cycling: 1 moves the
            /// colour of @p first to @p first + 1, and that of @p last to @p first; a negative
            /// @p steps turns the other way. Throws when they are not a range of entries, 0-255
            /// with @p first not past @p last.
            void cycle_palette(int first, int last, int steps = 1) requires (K == image_kind::indexed);
            /// Shows the palette mixed with @p to by @p amount: 0 shows it as set, 255 every entry
            /// @p to. Only what is shown changes: the colours drawn are still matched against the
            /// palette as set, and the palette calls above work on it.
            void fade_palette(const color& to, std::uint8_t amount) requires (K == image_kind::indexed);

            // ---- pixel modes -----------------------------------------------------------------

            /// olcPixelGameEngine's pixel modes, for the members. They apply to the shapes, the
            /// text and the pictures drawn in a colour; a palette entry drawn on an indexed canvas
            /// is written as it is, clear() fills as it is, and draw_image() says what applies to
            /// a picture's entries.

            /// How a colour drawn mixes with the pixel under it: none (olc's NORMAL, the default)
            /// or blend (olc's ALPHA), add, mul or mod.
            void set_blend_mode(blend_mode mode);
            /// Leave out the pixels of a colour whose alpha is below 255 (olc's MASK).
            void set_alpha_test(bool on);
            /// Scale the alpha of what is drawn by @p alpha out of 255 (olc's SetPixelBlend).
            void set_draw_alpha(std::uint8_t alpha);
            /// Make each pixel drawn the colour @p f makes, in place of the blend mode (olc's
            /// CUSTOM); an empty function returns to the blend mode.
            void set_draw_function(draw_function f);

            // ---- the pixels ------------------------------------------------------------------

            /// @brief The pixels to write row by row, until the lock ends. @see canvas_lock
            [[nodiscard]] canvas_lock <K> lock() &;
            /// A temporary canvas's pixels would be gone before they were shown.
            canvas_lock <K> lock() && = delete;

            // ---- the painter's target --------------------------------------------------------

            /**
             * @brief The painter's calls draw into the canvas, on the CPU, until the scope ends:
             *        WITH_TARGET(canvas) as a call. Cleared to @p clear first, if given, as
             *        clear() fills.
             *
             * Inside, render space is the canvas's pixels, the camera's view too. The painter's
             * shapes (primitives.hh), its lines and fills (draw_lines.hh) and clear() draw on the
             * canvas under the painter state: its colours (an indexed canvas takes the nearest
             * entry; entries are the members'), blend, line style, clip and pixel snapping, not
             * the canvas's pixel modes, which stay the members'. Rectangles, triangles, polygons
             * and wide lines cover the pixels they cover on a texture of the canvas's size;
             * points, one-pixel lines and circles are sdlpp's CPU forms of the same shapes.
             * Refused there: a line whose colour changes (a gradient), and what only a GPU target
             * takes: textures, pictures, text, sprites, geometry, meshes, layers and present().
             * clear() with no colour makes an RGBA canvas transparent and an indexed one entry
             * 0. A WITH_TARGET(texture) inside draws on the texture. The members draw as ever;
             * what is drawn shows at the next present(). ENFORCE: the application is running.
             */
            [[nodiscard]] canvas_target_scope bind(std::optional <color_type> clear = std::nullopt) &;
            /// A temporary canvas's pixels would be gone before they were shown.
            canvas_target_scope bind(std::optional <color_type> clear = std::nullopt) && = delete;

            // ---- presenting ------------------------------------------------------------------

            /**
             * @brief Shows the canvas over the whole GPU target bound now (its render size: the
             *        logical size where it has a logical presentation), each canvas pixel a block
             *        of target pixels, never mixed with its neighbours.
             *
             * A painter call, as draw_texture() is: in a scene, onto the target bound now, under
             * the painter state (its blend and clip), not the canvas's pixel modes. The pixels
             * are uploaded first when they were drawn on or locked since the last present(); a
             * palette change shows with no upload. ENFORCE: the pixels are not locked.
             */
            void present();
            /// @brief Shows the canvas stretched over @p dst, in render space. @see present()
            void present(const rect& dst);

        private:
            explicit canvas(std::shared_ptr <detail::canvas_core> core) noexcept;

            [[nodiscard]] detail::canvas_core& core() const;

            /// Shared with its locks, which keep the pixels they write alive.
            std::shared_ptr <detail::canvas_core> m_core;
    };

    /// @brief A canvas of palette entries: 256 colours, as a VGA program drew.
    using indexed_canvas = canvas <image_kind::indexed>;
    /// @brief A canvas of colours.
    using rgba_canvas = canvas <image_kind::rgba>;

    // Both kinds are instantiated once, in canvas.cc.
    extern template class NEUTRINO_EXPORT canvas_lock <image_kind::indexed>;
    extern template class NEUTRINO_EXPORT canvas_lock <image_kind::rgba>;
    extern template class NEUTRINO_EXPORT canvas <image_kind::indexed>;
    extern template class NEUTRINO_EXPORT canvas <image_kind::rgba>;
}
