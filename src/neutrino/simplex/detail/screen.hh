//
// Created by igor on 26/12/2026.
//

#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <neutrino/simplex/application.hh>
#include <sdlpp/video/palette.hh>
#include <sdlpp/video/renderer.hh>
#include <sdlpp/video/surface.hh>
#include <sdlpp/video/surface_renderer.hh>
#include <sdlpp/video/texture.hh>

namespace neutrino::simplex::detail {
    // What a simplex program set for its screen before startup.
    struct screen_settings {
        dim size;
        bool true_color = false;
        // The palette's colours, at most 256; empty for the VGA palette.
        std::vector <color> palette;
    };

    // A simplex program's screen: pixels on the CPU, 256 colours (INDEX8) or RGBA, drawn by
    // sdlpp's surface_renderer, and a streaming texture they are uploaded to when they changed.
    // On a 256-colour screen the texture shares a palette of its own, the palette as set mixed
    // by the fade: a palette change recolours the screen with no upload, and the pixels keep
    // being matched against the palette as set. Every call throws what SDL refuses.
    class screen {
        public:
            screen(sdlpp::renderer& renderer, const screen_settings& settings);

            screen(const screen&) = delete;
            screen& operator=(const screen&) = delete;

            void clear(const screen_color& c);
            void draw_point(const point& p, const screen_color& c);
            [[nodiscard]] color get_pixel(const point& p) const;
            [[nodiscard]] std::uint8_t get_index(const point& p) const;
            void draw_line(const point& a, const point& b, const screen_color& c);
            void draw_rect(const rect& r, const screen_color& c);
            void draw_rect_fill(const rect& r, const screen_color& c);
            void draw_circle(const point& centre, int radius, const screen_color& c);
            void draw_circle_fill(const point& centre, int radius, const screen_color& c);
            void draw_triangle(const point& a, const point& b, const point& c, const screen_color& col);
            void draw_triangle_fill(const point& a, const point& b, const point& c, const screen_color& col);
            void draw_text(const point& p, std::string_view text, const screen_color& c, int scale);
            void draw_image(const point& p, const image& img);

            void set_palette_color(int index, const color& c);
            [[nodiscard]] color get_palette_color(int index) const;
            void cycle_palette(int first, int last, int steps);
            void fade_palette(const color& to, std::uint8_t amount);

            void set_blend_mode(blend_mode mode);
            void set_alpha_test(bool on);
            void set_draw_alpha(std::uint8_t alpha);
            void set_draw_function(draw_function f);

            // Uploads the pixels if they changed since the last upload, then draws the screen
            // over the logical canvas of the target bound now, with no blending.
            void present(sdlpp::renderer& renderer);
            // The render device was reset: its textures are gone. The next present() makes the
            // texture again and uploads the pixels, which the reset did not touch.
            void device_reset() noexcept;
            // How many uploads present() made: for the tests.
            [[nodiscard]] std::uint64_t upload_count() const noexcept { return m_uploads; }

        private:
            // Sets what the next draw writes: a palette entry as it is on a 256-colour screen,
            // its colour on a true colour one, or a colour.
            void use(const screen_color& c);
            // The palette shown becomes the palette as set, mixed by the fade.
            void show_palette();
            [[nodiscard]] bool on_screen(const point& p) const noexcept;
            // Whether a picture is drawn by its entries: an indexed one on a 256-colour screen,
            // its palette the beginning of the screen's as it was at startup or as it is now.
            [[nodiscard]] bool keeps_entries(const image& img) const;
            void make_texture(sdlpp::renderer& renderer);

            dim m_size;
            bool m_true_color;
            // The palette as set: what colours are matched against, what get_pixel and the
            // numbers of a true colour screen give.
            sdlpp::palette m_palette;
            // The palette at startup, which art for the screen is made with.
            sdlpp::palette m_startup;
            // What the texture shows: the palette as set, mixed with m_fade_to by m_fade.
            sdlpp::palette m_shown;
            color m_fade_to{0, 0, 0, 255};
            std::uint8_t m_fade = 0;
            sdlpp::surface m_pixels;
            sdlpp::surface_renderer m_draw;
            std::optional <sdlpp::texture> m_texture;
            bool m_changed = true;
            std::uint64_t m_uploads = 0;
    };
}
