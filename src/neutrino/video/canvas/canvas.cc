//
// Created by igor on 26/12/2026.
//

#include <neutrino/video/canvas/canvas.hh>

#include <algorithm>
#include <cstdlib>
#include <utility>

#include <failsafe/enforce.hh>

#include "video/canvas/canvas_core.hh"
#include "video/painter/painter_context.hh"

namespace neutrino {
    // ---- canvas_lock ----------------------------------------------------------------------------

    template <image_kind K>
    canvas_lock <K>::canvas_lock(std::shared_ptr <detail::canvas_core> core, std::byte* pixels, std::ptrdiff_t pitch,
                                 int width, int height) noexcept
        : m_core(std::move(core)), m_pixels(pixels), m_pitch(pitch), m_width(width), m_height(height) {
        m_core->locked();
    }

    template <image_kind K>
    canvas_lock <K>::canvas_lock(canvas_lock&& other) noexcept
        : m_core(std::move(other.m_core)), m_pixels(other.m_pixels), m_pitch(other.m_pitch),
          m_width(other.m_width), m_height(other.m_height) {
    }

    template <image_kind K>
    canvas_lock <K>::~canvas_lock() {
        if (m_core != nullptr) {
            m_core->unlocked();
        }
    }

    // ---- canvas_target_scope --------------------------------------------------------------------

    // The target bound before is saved first, so the canvas binding is what ending puts back over.
    canvas_target_scope::canvas_target_scope(std::shared_ptr <detail::canvas_core> core)
        : m_core(std::move(core)), m_before(detail::save_target()) {
        detail::canvas_bound(m_core->binding());
    }

    canvas_target_scope::canvas_target_scope(canvas_target_scope&& other) noexcept
        : m_core(std::move(other.m_core)), m_before(other.m_before) {
    }

    canvas_target_scope& canvas_target_scope::operator=(canvas_target_scope&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        if (m_core != nullptr && other.m_core != nullptr && other.m_before.canvas == &m_core->binding()) {
            // Begun inside this scope: its canvas stays bound, and this scope's saved state
            // still puts back what was bound before this one began.
            m_core = std::move(other.m_core);
            return *this;
        }
        end();
        m_core = std::move(other.m_core);
        m_before = other.m_before;
        return *this;
    }

    canvas_target_scope::~canvas_target_scope() {
        end();
    }

    void canvas_target_scope::end() noexcept {
        if (m_core != nullptr) {
            detail::restore_target(m_before); // before the canvas can go: the painter points at it
            m_core.reset();
        }
    }

    // ---- canvas ---------------------------------------------------------------------------------

    template <image_kind K>
    canvas <K>::canvas(std::shared_ptr <detail::canvas_core> core) noexcept
        : m_core(std::move(core)) {
    }

    template <image_kind K>
    canvas <K>::canvas(canvas&& other) noexcept = default;

    template <image_kind K>
    canvas <K>& canvas <K>::operator=(canvas&& other) noexcept = default;

    template <image_kind K>
    canvas <K>::~canvas() = default;

    template <image_kind K>
    canvas <K> canvas <K>::create(dim size, std::source_location where) requires (K == image_kind::rgba) {
        return canvas(std::make_shared <detail::canvas_core>(size, nullptr, where));
    }

    template <image_kind K>
    canvas <K> canvas <K>::create(dim size, std::source_location where) requires (K == image_kind::indexed) {
        const palette vga = vga_palette();
        return canvas(std::make_shared <detail::canvas_core>(size, &vga, where));
    }

    template <image_kind K>
    canvas <K> canvas <K>::create(dim size, const palette& pal, std::source_location where)
        requires (K == image_kind::indexed) {
        return canvas(std::make_shared <detail::canvas_core>(size, &pal, where));
    }

    template <image_kind K>
    detail::canvas_core& canvas <K>::core() const {
        ENFORCE(m_core != nullptr, "the canvas was moved from");
        return *m_core;
    }

    template <image_kind K>
    dim canvas <K>::size() const {
        return core().size();
    }

    // ---- drawing --------------------------------------------------------------------------------

    template <image_kind K>
    void canvas <K>::clear() {
        if constexpr (K == image_kind::indexed) {
            core().clear(0);
        } else {
            core().clear(color{0, 0, 0, 255});
        }
    }

    template <image_kind K>
    void canvas <K>::clear(color_type c) {
        core().clear(c);
    }

    template <image_kind K>
    void canvas <K>::draw_point(int x, int y, color_type c) {
        core().draw_point(point{x, y}, c);
    }

    template <image_kind K>
    void canvas <K>::draw_point(const point& p, color_type c) {
        core().draw_point(p, c);
    }

    template <image_kind K>
    color canvas <K>::get_pixel(int x, int y) const {
        return core().get_pixel(point{x, y});
    }

    template <image_kind K>
    color canvas <K>::get_pixel(const point& p) const {
        return core().get_pixel(p);
    }

    template <image_kind K>
    std::uint8_t canvas <K>::get_index(int x, int y) const requires (K == image_kind::indexed) {
        return core().get_index(point{x, y});
    }

    template <image_kind K>
    std::uint8_t canvas <K>::get_index(const point& p) const requires (K == image_kind::indexed) {
        return core().get_index(p);
    }

    template <image_kind K>
    void canvas <K>::draw_line(int x1, int y1, int x2, int y2, color_type c) {
        core().draw_line(point{x1, y1}, point{x2, y2}, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line(const point& a, const point& b, color_type c) {
        core().draw_line(a, b, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line(const line& l, color_type c) {
        core().draw_line(l.start(), l.end(), c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_aa(int x1, int y1, int x2, int y2, color_type c) {
        core().draw_line_aa(point{x1, y1}, point{x2, y2}, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_aa(const point& a, const point& b, color_type c) {
        core().draw_line_aa(a, b, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_aa(const line& l, color_type c) {
        core().draw_line_aa(l.start(), l.end(), c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_thick(int x1, int y1, int x2, int y2, float w, color_type c) {
        core().draw_line_thick(point{x1, y1}, point{x2, y2}, w, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_thick(const point& a, const point& b, float w, color_type c) {
        core().draw_line_thick(a, b, w, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_thick(const line& l, float w, color_type c) {
        core().draw_line_thick(l.start(), l.end(), w, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_dashed(const point& a, const point& b, int dash, int gap, color_type c) {
        core().draw_line_dashed(a, b, dash, gap, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_dashed(const line& l, int dash, int gap, color_type c) {
        core().draw_line_dashed(l.start(), l.end(), dash, gap, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_dotted(const point& a, const point& b, int spacing, color_type c) {
        core().draw_line_dotted(a, b, spacing, c);
    }

    template <image_kind K>
    void canvas <K>::draw_line_dotted(const line& l, int spacing, color_type c) {
        core().draw_line_dotted(l.start(), l.end(), spacing, c);
    }

    template <image_kind K>
    void canvas <K>::draw_arrow(const point& from, const point& to, int head_size, float head_angle, color_type c) {
        core().draw_arrow(from, to, head_size, head_angle, 1.0f, c);
    }

    template <image_kind K>
    void canvas <K>::draw_arrow(const point& from, const point& to, int head_size, float head_angle, float thickness,
                                color_type c) {
        core().draw_arrow(from, to, head_size, head_angle, thickness, c);
    }

    template <image_kind K>
    void canvas <K>::draw_arrow(const line& l, int head_size, float head_angle, color_type c) {
        core().draw_arrow(l.start(), l.end(), head_size, head_angle, 1.0f, c);
    }

    template <image_kind K>
    void canvas <K>::draw_arrow(const line& l, int head_size, float head_angle, float thickness, color_type c) {
        core().draw_arrow(l.start(), l.end(), head_size, head_angle, thickness, c);
    }

    template <image_kind K>
    void canvas <K>::draw_cross(const point& centre, int size, color_type c) {
        core().draw_cross(centre, size, 1.0f, c);
    }

    template <image_kind K>
    void canvas <K>::draw_cross(const point& centre, int size, float thickness, color_type c) {
        core().draw_cross(centre, size, thickness, c);
    }

    template <image_kind K>
    void canvas <K>::draw_polyline(std::span <const point> points, color_type c, closed shape) {
        core().draw_polyline(points, c, shape);
    }

    template <image_kind K>
    void canvas <K>::draw_polyline(std::span <const render_pos> points, color_type c, closed shape) {
        core().draw_polyline(points, c, shape);
    }

    template <image_kind K>
    void canvas <K>::fill_polygon(std::span <const point> points, color_type c) {
        core().fill_polygon(points, c);
    }

    template <image_kind K>
    void canvas <K>::fill_polygon(std::span <const render_pos> points, color_type c) {
        core().fill_polygon(points, c);
    }

    namespace {
        // The rectangle with corners (@p x1, @p y1) and (@p x2, @p y2), either diagonal.
        [[nodiscard]] rect from_corners(int x1, int y1, int x2, int y2) noexcept {
            return {std::min(x1, x2), std::min(y1, y2), std::abs(x2 - x1), std::abs(y2 - y1)};
        }
    }

    template <image_kind K>
    void canvas <K>::draw_rect(int x1, int y1, int x2, int y2, color_type c) {
        core().draw_rect(from_corners(x1, y1, x2, y2), c);
    }

    template <image_kind K>
    void canvas <K>::draw_rect(const rect& r, color_type c) {
        core().draw_rect(r, c);
    }

    template <image_kind K>
    void canvas <K>::draw_rect_fill(int x1, int y1, int x2, int y2, color_type c) {
        core().draw_rect_fill(from_corners(x1, y1, x2, y2), c);
    }

    template <image_kind K>
    void canvas <K>::draw_rect_fill(const rect& r, color_type c) {
        core().draw_rect_fill(r, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle(int x, int y, int radius, color_type c) {
        core().draw_circle(point{x, y}, radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle(const point& centre, int radius, color_type c) {
        core().draw_circle(centre, radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle(const circle& shape, color_type c) {
        core().draw_circle(point{shape.x, shape.y}, shape.radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle_fill(int x, int y, int radius, color_type c) {
        core().draw_circle_fill(point{x, y}, radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle_fill(const point& centre, int radius, color_type c) {
        core().draw_circle_fill(centre, radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_circle_fill(const circle& shape, color_type c) {
        core().draw_circle_fill(point{shape.x, shape.y}, shape.radius, c);
    }

    template <image_kind K>
    void canvas <K>::draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, color_type c) {
        core().draw_triangle(point{x1, y1}, point{x2, y2}, point{x3, y3}, c);
    }

    template <image_kind K>
    void canvas <K>::draw_triangle(const point& a, const point& b, const point& c, color_type col) {
        core().draw_triangle(a, b, c, col);
    }

    template <image_kind K>
    void canvas <K>::draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, color_type c) {
        core().draw_triangle_fill(point{x1, y1}, point{x2, y2}, point{x3, y3}, c);
    }

    template <image_kind K>
    void canvas <K>::draw_triangle_fill(const point& a, const point& b, const point& c, color_type col) {
        core().draw_triangle_fill(a, b, c, col);
    }

    template <image_kind K>
    void canvas <K>::draw_text(int x, int y, std::string_view text, color_type c, int scale) {
        core().draw_text(point{x, y}, text, c, scale);
    }

    template <image_kind K>
    void canvas <K>::draw_text(const point& p, std::string_view text, color_type c, int scale) {
        core().draw_text(p, text, c, scale);
    }

    template <image_kind K>
    void canvas <K>::draw_image(int x, int y, const image& img) {
        core().draw_image(point{x, y}, img);
    }

    template <image_kind K>
    void canvas <K>::draw_image(const point& p, const image& img) {
        core().draw_image(p, img);
    }

    // ---- the palette ----------------------------------------------------------------------------

    template <image_kind K>
    void canvas <K>::set_palette(const palette& pal) requires (K == image_kind::indexed) {
        core().set_palette(pal);
    }

    template <image_kind K>
    void canvas <K>::set_palette_color(int index, const color& c) requires (K == image_kind::indexed) {
        core().set_palette_color(index, c);
    }

    template <image_kind K>
    color canvas <K>::get_palette_color(int index) const requires (K == image_kind::indexed) {
        return core().get_palette_color(index);
    }

    template <image_kind K>
    void canvas <K>::cycle_palette(int first, int last, int steps) requires (K == image_kind::indexed) {
        core().cycle_palette(first, last, steps);
    }

    template <image_kind K>
    void canvas <K>::fade_palette(const color& to, std::uint8_t amount) requires (K == image_kind::indexed) {
        core().fade_palette(to, amount);
    }

    // ---- pixel modes ----------------------------------------------------------------------------

    template <image_kind K>
    void canvas <K>::set_blend_mode(blend_mode mode) {
        core().set_blend_mode(mode);
    }

    template <image_kind K>
    void canvas <K>::set_alpha_test(bool on) {
        core().set_alpha_test(on);
    }

    template <image_kind K>
    void canvas <K>::set_draw_alpha(std::uint8_t alpha) {
        core().set_draw_alpha(alpha);
    }

    template <image_kind K>
    void canvas <K>::set_draw_function(draw_function f) {
        core().set_draw_function(std::move(f));
    }

    // ---- the painter's target, the pixels and presenting ----------------------------------------

    template <image_kind K>
    canvas_target_scope canvas <K>::bind(std::optional <color_type> clear) & {
        detail::canvas_core& c = core();      // ENFORCE: not moved from
        canvas_target_scope scope(m_core);
        if (clear) {
            c.clear(*clear);
        }
        return scope;
    }

    template <image_kind K>
    canvas_lock <K> canvas <K>::lock() & {
        detail::canvas_core& c = core();
        return canvas_lock <K>(m_core, c.pixels(), c.pitch(), c.size().width, c.size().height);
    }

    template <image_kind K>
    void canvas <K>::present() {
        core().present(std::nullopt);
    }

    template <image_kind K>
    void canvas <K>::present(const rect& dst) {
        core().present(dst);
    }

    template class canvas_lock <image_kind::indexed>;
    template class canvas_lock <image_kind::rgba>;
    template class canvas <image_kind::indexed>;
    template class canvas <image_kind::rgba>;
}
