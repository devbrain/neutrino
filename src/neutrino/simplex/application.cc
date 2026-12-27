//
// Created by igor on 18/10/2026.
//

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <failsafe/enforce.hh>
#include <neutrino/simplex/application.hh>
#include "simplex/detail/application_access.hh"
#include "simplex/detail/application_adapter.hh"
#include "simplex/detail/screen.hh"

namespace neutrino::simplex {
    struct application::impl {
        // The settings, until startup makes the engine application from them.
        std::optional <dim> m_canvas_size;
        std::string m_title;
        float m_scale = 1.0f;
        bool m_fullscreen = false;
        bool m_vsync = true;
        bool m_true_color = false;
        std::vector <color> m_palette;            // empty: the VGA palette
        std::unique_ptr <detail::application_adapter> m_app;

        void check_not_started(const char* setter) const {
            ENFORCE(!m_app, std::string(setter)
                            + " is for before startup: call it in the constructor, or let SIMPLEX_MAIN call it");
        }

        [[nodiscard]] detail::screen& screen() const {
            detail::screen* s = m_app ? m_app->screen() : nullptr;
            ENFORCE(s != nullptr, "the screen is drawn on from on_create() on, until on_destroy() returns");
            return *s;
        }
    };

    application::application()
        : m_pimpl(std::make_unique <impl>()) {
    }

    application::~application() = default;

    void application::set_canvas_size(int width_px, int height_px) {
        m_pimpl->check_not_started("set_canvas_size()");
        if (width_px <= 0 || height_px <= 0) {
            throw std::invalid_argument("Simplex canvas size must be positive");
        }
        m_pimpl->m_canvas_size = dim{width_px, height_px};
    }

    void application::set_title(std::string title) {
        m_pimpl->check_not_started("set_title()");
        m_pimpl->m_title = std::move(title);
    }

    void application::set_scale(float scale) {
        m_pimpl->check_not_started("set_scale()");
        if (!std::isfinite(scale) || scale <= 0.0f) {
            throw std::invalid_argument("Simplex scale must be finite and positive");
        }
        m_pimpl->m_scale = scale;
    }

    void application::set_fullscreen(bool fullscreen) {
        m_pimpl->check_not_started("set_fullscreen()");
        m_pimpl->m_fullscreen = fullscreen;
    }

    void application::set_vsync(bool vsync) {
        m_pimpl->check_not_started("set_vsync()");
        m_pimpl->m_vsync = vsync;
    }

    void application::set_palette(const palette& pal) {
        m_pimpl->check_not_started("set_palette()");
        if (!pal.is_valid() || pal.size() == 0) {
            throw std::invalid_argument("a Simplex palette must be a palette with colours");
        }
        if (pal.size() > 256) {
            throw std::invalid_argument("a Simplex palette has at most 256 colours, not " + std::to_string(pal.size()));
        }
        m_pimpl->m_palette = pal.to_vector();
    }

    void application::set_true_color(bool on) {
        m_pimpl->check_not_started("set_true_color()");
        m_pimpl->m_true_color = on;
    }

    dim application::canvas_size() const noexcept {
        return m_pimpl->m_canvas_size.value_or(dim{0, 0});
    }

    const std::vector <std::string>& application::arguments() const noexcept {
        static const std::vector <std::string> none;
        return m_pimpl->m_app ? m_pimpl->m_app->arguments() : none;
    }

    void application::clear(screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.clear(col); });
    }

    void application::draw_point(int x, int y, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_point(x, y, col); });
    }

    void application::draw_point(const point& p, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_point(p, col); });
    }

    color application::get_pixel(int x, int y) const {
        return m_pimpl->screen().visit([&](auto& s) { return s.get_pixel(x, y); });
    }

    color application::get_pixel(const point& p) const {
        return m_pimpl->screen().visit([&](auto& s) { return s.get_pixel(p); });
    }

    std::uint8_t application::get_index(int x, int y) const {
        return m_pimpl->screen().get_index(point{x, y});
    }

    std::uint8_t application::get_index(const point& p) const {
        return m_pimpl->screen().get_index(p);
    }

    void application::draw_line(int x1, int y1, int x2, int y2, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line(x1, y1, x2, y2, col); });
    }

    void application::draw_line(const point& a, const point& b, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line(a, b, col); });
    }

    void application::draw_line(const line& l, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line(l, col); });
    }

    void application::draw_line_aa(int x1, int y1, int x2, int y2, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_aa(x1, y1, x2, y2, col); });
    }

    void application::draw_line_aa(const point& a, const point& b, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_aa(a, b, col); });
    }

    void application::draw_line_aa(const line& l, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_aa(l, col); });
    }

    void application::draw_line_thick(int x1, int y1, int x2, int y2, float w, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_thick(x1, y1, x2, y2, w, col); });
    }

    void application::draw_line_thick(const point& a, const point& b, float w, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_thick(a, b, w, col); });
    }

    void application::draw_line_thick(const line& l, float w, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_thick(l, w, col); });
    }

    void application::draw_line_dashed(const point& a, const point& b, int dash, int gap, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_dashed(a, b, dash, gap, col); });
    }

    void application::draw_line_dashed(const line& l, int dash, int gap, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_dashed(l, dash, gap, col); });
    }

    void application::draw_line_dotted(const point& a, const point& b, int spacing, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_dotted(a, b, spacing, col); });
    }

    void application::draw_line_dotted(const line& l, int spacing, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_line_dotted(l, spacing, col); });
    }

    void application::draw_arrow(const point& from, const point& to, int head_size, float head_angle, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) {
            s.draw_arrow(from, to, head_size, head_angle, col);
        });
    }

    void application::draw_arrow(const point& from, const point& to, int head_size, float head_angle,
                                 float thickness, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) {
            s.draw_arrow(from, to, head_size, head_angle, thickness, col);
        });
    }

    void application::draw_arrow(const line& l, int head_size, float head_angle, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_arrow(l, head_size, head_angle, col); });
    }

    void application::draw_arrow(const line& l, int head_size, float head_angle, float thickness, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) {
            s.draw_arrow(l, head_size, head_angle, thickness, col);
        });
    }

    void application::draw_cross(const point& centre, int size, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_cross(centre, size, col); });
    }

    void application::draw_cross(const point& centre, int size, float thickness, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_cross(centre, size, thickness, col); });
    }

    void application::draw_polyline(std::span <const point> points, screen_color c, closed shape) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_polyline(points, col, shape); });
    }

    void application::draw_polyline(std::span <const render_pos> points, screen_color c, closed shape) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_polyline(points, col, shape); });
    }

    void application::fill_polygon(std::span <const point> points, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.fill_polygon(points, col); });
    }

    void application::fill_polygon(std::span <const render_pos> points, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.fill_polygon(points, col); });
    }

    void application::draw_rect(int x1, int y1, int x2, int y2, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_rect(x1, y1, x2, y2, col); });
    }

    void application::draw_rect(const rect& r, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_rect(r, col); });
    }

    void application::draw_rect_fill(int x1, int y1, int x2, int y2, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_rect_fill(x1, y1, x2, y2, col); });
    }

    void application::draw_rect_fill(const rect& r, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_rect_fill(r, col); });
    }

    void application::draw_circle(int x, int y, int radius, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle(x, y, radius, col); });
    }

    void application::draw_circle(const point& centre, int radius, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle(centre, radius, col); });
    }

    void application::draw_circle(const circle& shape, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle(shape, col); });
    }

    void application::draw_circle_fill(int x, int y, int radius, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle_fill(x, y, radius, col); });
    }

    void application::draw_circle_fill(const point& centre, int radius, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle_fill(centre, radius, col); });
    }

    void application::draw_circle_fill(const circle& shape, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_circle_fill(shape, col); });
    }

    void application::draw_triangle(int x1, int y1, int x2, int y2, int x3, int y3, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_triangle(x1, y1, x2, y2, x3, y3, col); });
    }

    void application::draw_triangle(const point& a, const point& b, const point& c, screen_color col) {
        m_pimpl->screen().draw(col, [&](auto& s, const auto& colour) { s.draw_triangle(a, b, c, colour); });
    }

    void application::draw_triangle_fill(int x1, int y1, int x2, int y2, int x3, int y3, screen_color c) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_triangle_fill(x1, y1, x2, y2, x3, y3, col); });
    }

    void application::draw_triangle_fill(const point& a, const point& b, const point& c, screen_color col) {
        m_pimpl->screen().draw(col, [&](auto& s, const auto& colour) { s.draw_triangle_fill(a, b, c, colour); });
    }

    void application::draw_text(int x, int y, std::string_view text, screen_color c, int scale) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_text(x, y, text, col, scale); });
    }

    void application::draw_text(const point& p, std::string_view text, screen_color c, int scale) {
        m_pimpl->screen().draw(c, [&](auto& s, const auto& col) { s.draw_text(p, text, col, scale); });
    }

    void application::draw_image(int x, int y, const image& img) {
        m_pimpl->screen().visit([&](auto& s) { s.draw_image(x, y, img); });
    }

    void application::draw_image(const point& p, const image& img) {
        m_pimpl->screen().visit([&](auto& s) { s.draw_image(p, img); });
    }

    void application::set_palette_color(int index, const color& c) {
        m_pimpl->screen().set_palette_color(index, c);
    }

    color application::get_palette_color(int index) const {
        return m_pimpl->screen().get_palette_color(index);
    }

    void application::cycle_palette(int first, int last, int steps) {
        m_pimpl->screen().cycle_palette(first, last, steps);
    }

    void application::fade_palette(const color& to, std::uint8_t amount) {
        m_pimpl->screen().fade_palette(to, amount);
    }

    void application::set_blend_mode(blend_mode mode) {
        m_pimpl->screen().visit([&](auto& s) { s.set_blend_mode(mode); });
    }

    void application::set_alpha_test(bool on) {
        m_pimpl->screen().visit([&](auto& s) { s.set_alpha_test(on); });
    }

    void application::set_draw_alpha(std::uint8_t alpha) {
        m_pimpl->screen().visit([&](auto& s) { s.set_draw_alpha(alpha); });
    }

    void application::set_draw_function(draw_function f) {
        m_pimpl->screen().visit([&](auto& s) { s.set_draw_function(std::move(f)); });
    }

    bool application::on_create() {
        return true;
    }

    bool application::on_close_requested() {
        return true;
    }

    void application::on_destroy() {
    }

    void detail::application_access::launch(application& app) {
        auto& settings = *app.m_pimpl;
        ENFORCE(!settings.m_app, "the Simplex application has already started");
        ENFORCE(settings.m_canvas_size.has_value(),
                "the Simplex canvas has no size: set it with set_canvas_size() before startup (SIMPLEX_MAIN does)");
        settings.m_app = std::make_unique <application_adapter>(
            &app, startup_settings{.canvas_size = *settings.m_canvas_size, .title = settings.m_title,
                                   .scale = settings.m_scale, .fullscreen = settings.m_fullscreen,
                                   .vsync = settings.m_vsync, .true_color = settings.m_true_color,
                                   .palette = settings.m_palette});
    }

    detail::application_adapter& detail::application_access::adapter(application& app) noexcept {
        return *app.m_pimpl->m_app;
    }

    sdlpp::abstract_application* detail::application_access::runtime(application& app) noexcept {
        return neutrino::detail::application_access::base(*app.m_pimpl->m_app);
    }
}
