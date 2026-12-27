//
// Created by igor on 26/12/2026.
//

#include "video/canvas/canvas_core.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <failsafe/enforce.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <onyx_font/bios_font.hh>
#include <onyx_font/text/utf8.hh>

#include "video/painter/draw_common.hh"
#include "video/painter/polygon_fill.hh"
#include "video/text/onyx_bitmap_font.hh"
#include "video/texture/target_geometry.hh"
#include "video/texture/texture_record.hh"

namespace neutrino::detail {
    namespace {
        // An indexed canvas's palette has every entry a byte can name.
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

        // @p pal's colours as entries 0 up, black past their end.
        [[nodiscard]] std::vector <color> entries_of(const palette& pal) {
            if (!pal.is_valid() || pal.size() == 0) {
                throw std::invalid_argument("a canvas palette must be a palette with colours");
            }
            if (pal.size() > palette_size) {
                throw std::invalid_argument("a canvas palette has at most 256 colours, not "
                                            + std::to_string(pal.size()));
            }
            std::vector <color> entries(palette_size, color{0, 0, 0, 255});
            const std::vector <color> given = pal.to_vector();
            std::copy(given.begin(), given.end(), entries.begin());
            return entries;
        }

        [[nodiscard]] sdlpp::palette make_palette(const std::vector <color>& entries) {
            auto made = checked(sdlpp::palette::create(palette_size));
            if (!entries.empty()) {
                checked(made.set_colors(entries));
            }
            return made;
        }

        [[nodiscard]] dim checked_size(dim size) {
            if (size.width <= 0 || size.height <= 0) {
                throw std::invalid_argument("a canvas needs a positive size, not " + std::to_string(size.width) + "x"
                                            + std::to_string(size.height));
            }
            return size;
        }

        [[nodiscard]] sdlpp::surface make_pixels(dim size, const sdlpp::palette* pal) {
            const auto format = pal == nullptr ? sdlpp::pixel_format_enum::RGBA8888 : sdlpp::pixel_format_enum::INDEX8;
            auto made = checked(sdlpp::surface::create_rgb(size.width, size.height, format));
            if (pal == nullptr) {
                // Opaque black, as an indexed canvas starts at entry 0.
                checked(made.fill(color{0, 0, 0, 255}));
            } else {
                checked(made.set_palette(*pal));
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

        // Render positions as points sdlpp takes, which it rounds to the nearest pixel.
        [[nodiscard]] const std::vector <sdlpp::point <float>>& as_sdl(std::span <const render_pos> points) {
            static std::vector <sdlpp::point <float>> converted;
            converted.clear();
            for (const render_pos& p : points) {
                converted.push_back({p.x, p.y});
            }
            return converted;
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

    canvas_core::canvas_core(dim size, const palette* pal, std::source_location where)
        : canvas_core(checked_size(size), pal != nullptr, pal != nullptr ? entries_of(*pal) : std::vector <color>{},
                      where) {
    }

    canvas_core::canvas_core(dim size, bool indexed, const std::vector <color>& entries, std::source_location where)
        : m_size(size),
          m_indexed(indexed),
          m_where(where),
          m_palette(make_palette(entries)),
          m_given(make_palette(entries)),
          m_shown(make_palette(entries)),
          m_pixels(make_pixels(m_size, m_indexed ? &m_palette : nullptr)),
          m_draw(m_pixels),
          m_paint(m_pixels),
          m_binding(m_paint, m_size, m_indexed, m_changed) {
    }

    void canvas_core::require_indexed(const char* call) const {
        ENFORCE(m_indexed, call, "works on an indexed canvas; this one is RGBA");
    }

    void canvas_core::use(const pixel_color& c) {
        if (!c.is_index()) {
            checked(m_draw.set_draw_color(c.rgba()));
        } else {
            require_indexed("a palette entry");
            checked(m_draw.set_draw_index(c.index()));
        }
        m_changed = true;
    }

    void canvas_core::clear(const pixel_color& c) {
        use(c);
        checked(m_draw.clear());
    }

    void canvas_core::draw_point(const point& p, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_point(p));
    }

    bool canvas_core::on_canvas(const point& p) const noexcept {
        return p.x >= 0 && p.y >= 0 && p.x < m_size.width && p.y < m_size.height;
    }

    color canvas_core::get_pixel(const point& p) const {
        if (!on_canvas(p)) {
            return color{0, 0, 0, 0};
        }
        const auto bytes = m_pixels.pixels();
        const std::size_t row = static_cast <std::size_t>(p.y) * m_pixels.pitch();
        if (m_indexed) {
            return m_palette.get_color(bytes[row + static_cast <std::size_t>(p.x)]);
        }
        std::uint32_t value = 0;
        std::memcpy(&value, bytes.data() + row + 4 * static_cast <std::size_t>(p.x), sizeof value);
        return color{static_cast <std::uint8_t>(value >> 24), static_cast <std::uint8_t>(value >> 16),
                     static_cast <std::uint8_t>(value >> 8), static_cast <std::uint8_t>(value)};
    }

    std::uint8_t canvas_core::get_index(const point& p) const {
        require_indexed("get_index()");
        if (!on_canvas(p)) {
            return 0;
        }
        return m_pixels.pixels()[static_cast <std::size_t>(p.y) * m_pixels.pitch() + static_cast <std::size_t>(p.x)];
    }

    void canvas_core::draw_line(const point& a, const point& b, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_line(a, b));
    }

    void canvas_core::draw_line_aa(const point& a, const point& b, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_line_aa(a, b));
    }

    void canvas_core::draw_line_thick(const point& a, const point& b, float w, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_line_thick_solid(a, b, w));
    }

    void canvas_core::draw_line_dashed(const point& a, const point& b, int dash, int gap, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_line_dashed(a, b, static_cast <float>(dash), static_cast <float>(gap)));
    }

    void canvas_core::draw_line_dotted(const point& a, const point& b, int spacing, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_line_dotted(a, b, static_cast <float>(spacing)));
    }

    void canvas_core::draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                                 const pixel_color& c) {
        use(c);
        checked(m_draw.draw_arrow(from, to, static_cast <float>(head_size), head_angle, thickness));
    }

    void canvas_core::draw_cross(const point& centre, int size, float thickness, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_cross(centre, static_cast <float>(size), thickness));
    }

    void canvas_core::draw_polyline(std::span <const point> points, const pixel_color& c, closed shape) {
        if (points.size() < 2) {
            return;
        }
        use(c);
        checked(m_draw.draw_polygon(points, shape == closed::yes));
    }

    void canvas_core::draw_polyline(std::span <const render_pos> points, const pixel_color& c, closed shape) {
        if (points.size() < 2) {
            return;
        }
        use(c);
        checked(m_draw.draw_polygon(as_sdl(points), shape == closed::yes));
    }

    void canvas_core::fill_polygon(std::span <const point> points, const pixel_color& c) {
        static std::vector <render_pos> positions;
        positions.clear();
        for (const point& p : points) {
            positions.push_back({static_cast <float>(p.x), static_cast <float>(p.y)});
        }
        fill_polygon(std::span <const render_pos>(positions), c);
    }

    void canvas_core::fill_polygon(std::span <const render_pos> points, const pixel_color& c) {
        // The painter's polygon, checked as the painter checks it. Its positions put a pixel's
        // centre half a pixel past its corner; the surface's, at its corner.
        const std::span <const euler::point2f> polygon = drawing::polygon_to_fill(points);
        if (polygon.empty()) {
            return;
        }
        static std::vector <sdlpp::point <double>> corners;
        corners.clear();
        for (const euler::point2f& p : polygon) {
            corners.push_back({static_cast <double>(p.x) - 0.5, static_cast <double>(p.y) - 0.5});
        }
        use(c);
        checked(m_draw.fill_polygon_area(corners));
    }

    void canvas_core::draw_rect(const rect& r, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_rect(r));
    }

    void canvas_core::draw_rect_fill(const rect& r, const pixel_color& c) {
        use(c);
        checked(m_draw.fill_rect(r));
    }

    void canvas_core::draw_circle(const point& centre, int radius, const pixel_color& c) {
        use(c);
        checked(m_draw.draw_circle(centre, radius));
    }

    void canvas_core::draw_circle_fill(const point& centre, int radius, const pixel_color& c) {
        use(c);
        checked(m_draw.fill_circle(centre, radius));
    }

    void canvas_core::draw_triangle(const point& a, const point& b, const point& c, const pixel_color& col) {
        use(col);
        checked(m_draw.draw_polygon(std::array <point, 3>{a, b, c}));
    }

    void canvas_core::draw_triangle_fill(const point& a, const point& b, const point& c, const pixel_color& col) {
        use(col);
        checked(m_draw.fill_polygon(std::array <point, 3>{a, b, c}));
    }

    void canvas_core::draw_text(const point& p, std::string_view text, const pixel_color& c, int scale) {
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
                    const int first = gx;
                    while (gx < view.width() && lit(gx, gy)) {
                        ++gx;
                    }
                    checked(m_draw.fill_rect(rect{pen.x + first * scale, pen.y + gy * scale,
                                                  (gx - first) * scale, scale}));
                }
            }
            pen.x += view.width() * scale;
        }
    }

    bool canvas_core::made_for_given(const image& img) const {
        const sdlpp::const_palette_ref theirs = img.get_palette();
        if (!m_indexed || !theirs.is_valid()) {
            return false;
        }
        const auto want = theirs.colors();
        const auto have = m_given.colors();
        return want.size() <= have.size()
               && std::equal(want.begin(), want.end(), have.begin(), [](const auto& a, const auto& b) {
                   return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
               });
    }

    void canvas_core::draw_image(const point& p, const image& img) {
        // Drawn as the shapes are, through the pixel modes: the picture is a source of colours,
        // or of entries where it was made for the canvas's palette.
        const sdlpp::surface_renderer picture(img);
        if (made_for_given(img)) {
            checked(m_draw.blend_surface_indices(picture, std::optional <sdlpp::rect <int>>{}, p));
        } else {
            const sdlpp::blend_mode mode = checked(m_draw.get_draw_blend_mode());
            checked(m_draw.blend_surface(picture, std::optional <sdlpp::rect <int>>{}, p, mode));
        }
        m_changed = true;
    }

    void canvas_core::set_palette(const palette& pal) {
        require_indexed("set_palette()");
        const std::vector <color> entries = entries_of(pal);
        checked(m_palette.set_colors(entries));
        checked(m_given.set_colors(entries));
        show_palette();
    }

    void canvas_core::set_palette_color(int index, const color& c) {
        require_indexed("set_palette_color()");
        require_entry(index);
        checked(m_palette.set_color(static_cast <std::size_t>(index), c));
        show_palette();
    }

    color canvas_core::get_palette_color(int index) const {
        require_indexed("get_palette_color()");
        require_entry(index);
        return m_palette.get_color(static_cast <std::size_t>(index));
    }

    void canvas_core::cycle_palette(int first, int last, int steps) {
        require_indexed("cycle_palette()");
        checked(m_palette.cycle(first, last, steps));
        show_palette();
    }

    void canvas_core::fade_palette(const color& to, std::uint8_t amount) {
        require_indexed("fade_palette()");
        m_fade_to = to;
        m_fade = amount;
        show_palette();
    }

    void canvas_core::show_palette() {
        if (m_fade == 0) {
            checked(m_shown.copy_from(m_palette));
        } else {
            checked(m_shown.mix(m_palette, m_fade_to, m_fade));
        }
    }

    void canvas_core::set_blend_mode(blend_mode mode) {
        checked(m_draw.set_draw_blend_mode(to_sdl(mode)));
    }

    void canvas_core::set_alpha_test(bool on) {
        checked(m_draw.set_alpha_test(on));
    }

    void canvas_core::set_draw_alpha(std::uint8_t alpha) {
        checked(m_draw.set_draw_alpha_mod(alpha));
    }

    void canvas_core::set_draw_function(draw_function f) {
        checked(m_draw.set_draw_function(std::move(f)));
    }

    std::byte* canvas_core::pixels() noexcept {
        return reinterpret_cast <std::byte*>(m_pixels.pixels().data());
    }

    std::ptrdiff_t canvas_core::pitch() const noexcept {
        return static_cast <std::ptrdiff_t>(m_pixels.pitch());
    }

    void canvas_core::unlocked() noexcept {
        --m_locks;
        m_changed = true;
    }

    void canvas_core::make_texture() {
        std::optional <texture> made = m_indexed
                                           ? texture_internal::create_indexed(m_size, m_shown, m_where)
                                           : texture::create(m_size, texture_access::streaming,
                                                             pixel_format::RGBA8888, m_where);
        if (!made) {
            throw std::runtime_error("the canvas's texture could not be made: " + std::to_string(m_size.width) + "x"
                                     + std::to_string(m_size.height) + (m_indexed ? " INDEX8" : " RGBA8888"));
        }
        // A render device reset empties it: the pixels, which the reset did not touch, go up
        // again at the next present().
        made->on_lost([this](texture&) { m_changed = true; });
        m_texture.emplace(std::move(*made));
        m_changed = true;
    }

    void canvas_core::present(const std::optional <rect>& dst) {
        (void) drawing::gpu_target_draws("present()");
        ENFORCE(m_locks == 0, "present(): the canvas's pixels are locked");
        if (!m_texture) {
            make_texture();
        }
        if (m_changed) {
            checked(m_texture->native().update(m_pixels.pixels().data(), static_cast <int>(m_pixels.pitch())));
            m_changed = false;
            ++m_uploads;
        }
        if (dst) {
            draw_texture(*m_texture, *dst);
        } else {
            const dim units = bound_target_geometry().units();
            draw_texture(*m_texture, rect{0, 0, units.width, units.height});
        }
    }
}
