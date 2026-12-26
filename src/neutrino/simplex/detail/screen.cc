//
// Created by igor on 26/12/2026.
//

#include "simplex/detail/screen.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include <failsafe/enforce.hh>
#include <onyx_font/bios_font.hh>
#include <onyx_font/text/utf8.hh>

#include "video/text/onyx_bitmap_font.hh"

namespace neutrino::simplex::detail {
    namespace {
        // A 256-colour screen's palette has every entry a byte can name.
        constexpr int palette_size = 256;

        template <typename T>
        T checked(sdlpp::expected <T, std::string> result) {
            if (!result) {
                throw std::runtime_error(result.error());
            }
            if constexpr (!std::is_void_v <T>) {
                return std::move(*result);
            }
        }

        // @p colours as entries 0 up, black past their end; the VGA palette for none.
        [[nodiscard]] sdlpp::palette make_palette(const std::vector <color>& colours) {
            std::vector <color> entries(palette_size, color{0, 0, 0, 255});
            const std::vector <color> vga = colours.empty() ? vga_palette().to_vector() : std::vector <color>{};
            const std::vector <color>& given = colours.empty() ? vga : colours;
            ENFORCE(given.size() <= entries.size(), "a simplex palette has at most 256 colours, not", given.size());
            std::copy(given.begin(), given.end(), entries.begin());
            auto made = checked(sdlpp::palette::create(palette_size));
            checked(made.set_colors(entries));
            return made;
        }

        [[nodiscard]] sdlpp::surface make_pixels(const screen_settings& settings, const sdlpp::palette& pal) {
            const auto format = settings.true_color ? sdlpp::pixel_format_enum::RGBA32
                                                    : sdlpp::pixel_format_enum::INDEX8;
            auto made = checked(sdlpp::surface::create_rgb(settings.size.width, settings.size.height, format));
            if (settings.true_color) {
                // Opaque black, as the 256-colour screen starts at entry 0.
                checked(made.fill(color{0, 0, 0, 255}));
            } else {
                checked(made.set_palette(pal));
            }
            return made;
        }

        [[nodiscard]] sdlpp::blend_mode to_sdl(blend_mode mode) {
            switch (mode) {
                case blend_mode::none:
                    return sdlpp::blend_mode::none;
                case blend_mode::blend:
                    return sdlpp::blend_mode::blend;
                case blend_mode::add:
                    return sdlpp::blend_mode::add;
                case blend_mode::mul:
                    return sdlpp::blend_mode::mul;
                case blend_mode::mod:
                    return sdlpp::blend_mode::mod;
            }
            throw std::invalid_argument("not a blend mode: " + std::to_string(static_cast <std::uint32_t>(mode)));
        }

        void require_entry(int index) {
            ENFORCE(index >= 0 && index < palette_size, "palette entry", index, "is not 0-255");
        }

        // The built-in font and what its glyphs are called by.
        struct builtin_text {
            const onyx_font::bitmap_font& font = onyx_font::bios_font_8x8();
            glyph_mapping mapping = convert_bitmap_font(font).mapping;
            std::uint32_t unknown = mapping.find(U'?').value_or(0);
        };

        [[nodiscard]] const builtin_text& text_font() {
            static const builtin_text font;
            return font;
        }
    }

    screen::screen(sdlpp::renderer& renderer, const screen_settings& settings)
        : m_size(settings.size),
          m_true_color(settings.true_color),
          m_palette(make_palette(settings.palette)),
          m_startup(make_palette(settings.palette)),
          m_shown(make_palette(settings.palette)),
          m_pixels(make_pixels(settings, m_palette)),
          m_draw(m_pixels) {
        make_texture(renderer);
    }

    void screen::make_texture(sdlpp::renderer& renderer) {
        const int w = m_size.width;
        const int h = m_size.height;
        auto made = m_true_color
                        ? sdlpp::texture::create(renderer, sdlpp::pixel_format_enum::RGBA32,
                                                 sdlpp::texture_access::streaming, w, h)
                        : sdlpp::texture::create(renderer, sdlpp::pixel_format_enum::INDEX8,
                                                 sdlpp::texture_access::streaming, w, h, m_shown);
        sdlpp::texture t = checked(std::move(made));
        // Pixel art: each screen pixel a block of window pixels, never mixed with its neighbours.
        checked(t.set_scale_mode(sdlpp::scale_mode::nearest));
        checked(t.set_blend_mode(sdlpp::blend_mode::none));
        m_texture.emplace(std::move(t));
        m_changed = true;
    }

    void screen::use(const screen_color& c) {
        if (!c.is_index()) {
            checked(m_draw.set_draw_color(c.rgba()));
        } else if (m_true_color) {
            checked(m_draw.set_draw_color(m_palette.get_color(c.index())));
        } else {
            checked(m_draw.set_draw_index(c.index()));
        }
        m_changed = true;
    }

    void screen::clear(const screen_color& c) {
        use(c);
        checked(m_draw.clear());
    }

    void screen::draw_point(const point& p, const screen_color& c) {
        use(c);
        checked(m_draw.draw_point(p));
    }

    bool screen::on_screen(const point& p) const noexcept {
        return p.x >= 0 && p.y >= 0 && p.x < m_size.width && p.y < m_size.height;
    }

    color screen::get_pixel(const point& p) const {
        if (!on_screen(p)) {
            return color{0, 0, 0, 0};
        }
        const auto bytes = m_pixels.pixels();
        const std::size_t row = static_cast <std::size_t>(p.y) * m_pixels.pitch();
        if (!m_true_color) {
            return m_palette.get_color(bytes[row + static_cast <std::size_t>(p.x)]);
        }
        const std::size_t at = row + 4 * static_cast <std::size_t>(p.x);
        return color{bytes[at], bytes[at + 1], bytes[at + 2], bytes[at + 3]};
    }

    std::uint8_t screen::get_index(const point& p) const {
        ENFORCE(!m_true_color, "get_index() reads a 256-colour screen; this one is true colour: use get_pixel()");
        if (!on_screen(p)) {
            return 0;
        }
        return m_pixels.pixels()[static_cast <std::size_t>(p.y) * m_pixels.pitch() + static_cast <std::size_t>(p.x)];
    }

    void screen::draw_line(const point& a, const point& b, const screen_color& c) {
        use(c);
        checked(m_draw.draw_line(a, b));
    }

    void screen::draw_rect(const rect& r, const screen_color& c) {
        use(c);
        checked(m_draw.draw_rect(r));
    }

    void screen::draw_rect_fill(const rect& r, const screen_color& c) {
        use(c);
        checked(m_draw.fill_rect(r));
    }

    void screen::draw_circle(const point& centre, int radius, const screen_color& c) {
        use(c);
        checked(m_draw.draw_circle(centre, radius));
    }

    void screen::draw_circle_fill(const point& centre, int radius, const screen_color& c) {
        use(c);
        checked(m_draw.fill_circle(centre, radius));
    }

    void screen::draw_triangle(const point& a, const point& b, const point& c, const screen_color& col) {
        use(col);
        checked(m_draw.draw_polygon(std::array <point, 3>{a, b, c}));
    }

    void screen::draw_triangle_fill(const point& a, const point& b, const point& c, const screen_color& col) {
        use(col);
        checked(m_draw.fill_polygon(std::array <point, 3>{a, b, c}));
    }

    void screen::draw_text(const point& p, std::string_view text, const screen_color& c, int scale) {
        ENFORCE(scale >= 1, "draw_text: the scale is at least 1, not", scale);
        const builtin_text& builtin = text_font();
        use(c);
        point pen = p;
        std::size_t at = 0;
        while (at < text.size()) {
            const auto [code, bytes] = onyx_font::utf8_decode_one(text.substr(at));
            at += static_cast <std::size_t>(std::max(bytes, 1));
            if (code == U'\n') {
                pen.x = p.x;
                pen.y += builtin.font.get_metrics().pixel_height * scale;
                continue;
            }
            const std::uint32_t glyph = builtin.mapping.find(code).value_or(builtin.unknown);
            const onyx_font::bitmap_view view = builtin.font.get_glyph(static_cast <char32_t>(glyph));
            const auto lit = [&view](int gx, int gy) {
                return view.pixel(static_cast <std::uint16_t>(gx), static_cast <std::uint16_t>(gy));
            };
            // Each run of lit font pixels in a row is one rectangle.
            for (int gy = 0; gy < view.height(); ++gy) {
                int gx = 0;
                while (gx < view.width()) {
                    if (!lit(gx, gy)) {
                        ++gx;
                        continue;
                    }
                    const int start = gx;
                    while (gx < view.width() && lit(gx, gy)) {
                        ++gx;
                    }
                    checked(m_draw.fill_rect(rect{pen.x + start * scale, pen.y + gy * scale,
                                                  (gx - start) * scale, scale}));
                }
            }
            pen.x += view.width() * scale;
        }
    }

    bool screen::keeps_entries(const image& img) const {
        const sdlpp::const_palette_ref theirs = img.get_palette();
        if (m_true_color || !theirs.is_valid()) {
            return false;
        }
        const auto begins = [&](const sdlpp::palette& ours) {
            const auto want = theirs.colors();
            const auto have = ours.colors();
            return want.size() <= have.size()
                   && std::equal(want.begin(), want.end(), have.begin(), [](const auto& a, const auto& b) {
                       return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
                   });
        };
        return begins(m_startup) || begins(m_palette);
    }

    void screen::draw_image(const point& p, const image& img) {
        // Drawn as the shapes are, through the pixel modes: the picture is a source of colours,
        // or of entries where it was made for the screen's palette.
        const sdlpp::surface_renderer picture(img);
        if (keeps_entries(img)) {
            checked(m_draw.blend_surface_indices(picture, std::optional <sdlpp::rect <int>>{}, p));
        } else {
            const sdlpp::blend_mode mode = checked(m_draw.get_draw_blend_mode());
            checked(m_draw.blend_surface(picture, std::optional <sdlpp::rect <int>>{}, p, mode));
        }
        m_changed = true;
    }

    void screen::set_palette_color(int index, const color& c) {
        require_entry(index);
        checked(m_palette.set_color(static_cast <std::size_t>(index), c));
        show_palette();
    }

    color screen::get_palette_color(int index) const {
        require_entry(index);
        return m_palette.get_color(static_cast <std::size_t>(index));
    }

    void screen::cycle_palette(int first, int last, int steps) {
        require_entry(first);
        require_entry(last);
        ENFORCE(first <= last, "cycle_palette: entry", first, "is past entry", last);
        checked(m_palette.cycle(first, last, steps));
        show_palette();
    }

    void screen::fade_palette(const color& to, std::uint8_t amount) {
        ENFORCE(!m_true_color, "fade_palette() fades what a 256-colour screen shows; this one is true colour");
        m_fade_to = to;
        m_fade = amount;
        show_palette();
    }

    void screen::show_palette() {
        if (m_fade == 0) {
            checked(m_shown.copy_from(m_palette));
        } else {
            checked(m_shown.mix(m_palette, m_fade_to, m_fade));
        }
    }

    void screen::set_blend_mode(blend_mode mode) {
        checked(m_draw.set_draw_blend_mode(to_sdl(mode)));
    }

    void screen::set_alpha_test(bool on) {
        checked(m_draw.set_alpha_test(on));
    }

    void screen::set_draw_alpha(std::uint8_t alpha) {
        checked(m_draw.set_draw_alpha_mod(alpha));
    }

    void screen::set_draw_function(draw_function f) {
        checked(m_draw.set_draw_function(std::move(f)));
    }

    void screen::present(sdlpp::renderer& renderer) {
        if (!m_texture) {
            make_texture(renderer);
        }
        if (m_changed) {
            checked(m_texture->update(m_pixels.pixels().data(), static_cast <int>(m_pixels.pitch())));
            m_changed = false;
            ++m_uploads;
        }
        const sdlpp::rect <float> whole{0.0f, 0.0f, static_cast <float>(m_size.width),
                                       static_cast <float>(m_size.height)};
        checked(renderer.copy(*m_texture, std::nullopt, whole));
    }

    void screen::device_reset() noexcept {
        m_texture.reset();
    }
}
