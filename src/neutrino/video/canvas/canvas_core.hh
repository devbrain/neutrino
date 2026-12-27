//
// Created by igor on 26/12/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <source_location>
#include <span>
#include <string_view>
#include <vector>

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/canvas/pixel_color.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/texture/texture.hh>
#include <sdlpp/video/palette.hh>
#include <sdlpp/video/surface.hh>
#include <sdlpp/video/surface_renderer.hh>

#include "video/painter/canvas_binding.hh"

namespace neutrino::detail {
    // What a canvas is, for either kind: pixels on the CPU, 256 colours (INDEX8) or RGBA8888,
    // drawn by sdlpp's surface_renderer, and a streaming texture they are uploaded to at
    // present() when they changed. An indexed canvas's texture shares a palette of its own, the
    // palette as set mixed by the fade: a palette change recolours the canvas with no upload,
    // and the pixels keep being matched against the palette as set. The members draw with one
    // surface_renderer, under the canvas's pixel modes; the painter's calls in a WITH_TARGET
    // block with another, lent to the painter (binding()), under the painter state. The public
    // canvas<K> checks what its kind allows; here the kind is a flag. Every call throws what SDL
    // refuses.
    class canvas_core {
        public:
            // An indexed canvas with @p pal's colours as entries 0 up, black past them; an RGBA
            // one, opaque black, when @p pal is null. @p where is the program's create() call.
            // Throws std::invalid_argument for a size that is not positive, or a palette that
            // is invalid, empty or over 256 colours.
            canvas_core(dim size, const palette* pal, std::source_location where);

            canvas_core(const canvas_core&) = delete;
            canvas_core& operator=(const canvas_core&) = delete;

            [[nodiscard]] dim size() const noexcept { return m_size; }
            [[nodiscard]] bool indexed() const noexcept { return m_indexed; }

            void clear(const pixel_color& c);
            void draw_point(const point& p, const pixel_color& c);
            [[nodiscard]] color get_pixel(const point& p) const;
            [[nodiscard]] std::uint8_t get_index(const point& p) const;
            void draw_line(const point& a, const point& b, const pixel_color& c);
            void draw_line_aa(const point& a, const point& b, const pixel_color& c);
            void draw_line_thick(const point& a, const point& b, float w, const pixel_color& c);
            void draw_line_dashed(const point& a, const point& b, int dash, int gap, const pixel_color& c);
            void draw_line_dotted(const point& a, const point& b, int spacing, const pixel_color& c);
            void draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                            const pixel_color& c);
            void draw_cross(const point& centre, int size, float thickness, const pixel_color& c);
            void draw_polyline(std::span <const point> points, const pixel_color& c, closed shape);
            void draw_polyline(std::span <const render_pos> points, const pixel_color& c, closed shape);
            void fill_polygon(std::span <const point> points, const pixel_color& c);
            void fill_polygon(std::span <const render_pos> points, const pixel_color& c);
            void draw_rect(const rect& r, const pixel_color& c);
            void draw_rect_fill(const rect& r, const pixel_color& c);
            void draw_circle(const point& centre, int radius, const pixel_color& c);
            void draw_circle_fill(const point& centre, int radius, const pixel_color& c);
            void draw_triangle(const point& a, const point& b, const point& c, const pixel_color& col);
            void draw_triangle_fill(const point& a, const point& b, const point& c, const pixel_color& col);
            void draw_text(const point& p, std::string_view text, const pixel_color& c, int scale);
            void draw_image(const point& p, const image& img);

            void set_palette(const palette& pal);
            void set_palette_color(int index, const color& c);
            [[nodiscard]] color get_palette_color(int index) const;
            void cycle_palette(int first, int last, int steps);
            void fade_palette(const color& to, std::uint8_t amount);

            void set_blend_mode(blend_mode mode);
            void set_alpha_test(bool on);
            void set_draw_alpha(std::uint8_t alpha);
            void set_draw_function(draw_function f);

            // The pixels, for a lock: the first row and the bytes from one row to the next.
            [[nodiscard]] std::byte* pixels() noexcept;
            [[nodiscard]] std::ptrdiff_t pitch() const noexcept;
            // A lock of the pixels begins and ends: the pixels changed when it ends.
            void locked() noexcept { ++m_locks; }
            void unlocked() noexcept;

            // Uploads the pixels if they changed since the last upload, then draws the canvas
            // over @p dst, or the whole target bound now, as draw_texture() draws a texture.
            // ENFORCE: no canvas is bound.
            void present(const std::optional <rect>& dst);
            // What canvas::bind() lends the painter.
            [[nodiscard]] const canvas_binding& binding() const noexcept { return m_binding; }
            // How many uploads present() made: for the tests.
            [[nodiscard]] std::uint64_t upload_count() const noexcept { return m_uploads; }

        private:
            canvas_core(dim size, bool indexed, const std::vector <color>& entries, std::source_location where);

            // Sets what the next draw writes: a palette entry as it is, or a colour.
            void use(const pixel_color& c);
            // The palette shown becomes the palette as set, mixed by the fade.
            void show_palette();
            [[nodiscard]] bool on_canvas(const point& p) const noexcept;
            // Whether a picture is made for the palette as create() or set_palette() gave it: an
            // indexed one on an indexed canvas, its palette the beginning of that one. (One made
            // for the palette as it is now keeps its entries in any draw: the pixels' own palette
            // is that one.)
            [[nodiscard]] bool made_for_given(const image& img) const;
            void require_indexed(const char* call) const;
            void make_texture();

            dim m_size;
            bool m_indexed;
            // Where the program made it: what a texture lost at a render reset is named by.
            std::source_location m_where;
            // The palette as set: what colours are matched against, what get_pixel gives.
            sdlpp::palette m_palette;
            // The palette as create() or set_palette() gave it, which art for the canvas is made
            // with; cycle_palette() and set_palette_color() change only the one above.
            sdlpp::palette m_given;
            // What the texture shows: the palette as set, mixed with m_fade_to by m_fade.
            sdlpp::palette m_shown;
            color m_fade_to{0, 0, 0, 255};
            std::uint8_t m_fade = 0;
            sdlpp::surface m_pixels;
            // The members' renderer, whose state is the pixel modes.
            sdlpp::surface_renderer m_draw;
            // The painter's, whose state every painter call sets.
            sdlpp::surface_renderer m_paint;
            // After m_shown, which it shares on an indexed canvas: destroyed before it.
            std::optional <texture> m_texture;
            bool m_changed = true;
            int m_locks = 0;
            std::uint64_t m_uploads = 0;
            // m_paint, the size and m_changed, for the painter.
            canvas_binding m_binding;
    };

    // The engine's and the tests' way in: a canvas's core.
    struct canvas_access {
        template <image_kind K>
        [[nodiscard]] static canvas_core& core(const canvas <K>& c) {
            return c.core();
        }
    };
}
