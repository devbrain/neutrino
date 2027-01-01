#include "lines.hh"
#include "../screen/display.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace demoscene {

namespace {

constexpr int width = window_320x240.size.width;      // RETRO's screen
constexpr int height = window_320x240.size.height;

} // namespace

void check_screen_buffer(std::span <const std::uint8_t> buffer, int buffer_width, int buffer_height,
                         const char* what) {
    const auto columns = static_cast <std::size_t>(std::max(buffer_width, 1));
    if (buffer_width < 0 || buffer_height < 0 || buffer.size() / columns < static_cast <std::size_t>(buffer_height)) {
        throw std::invalid_argument(std::string(what) + ": a buffer shorter than its screen");
    }
}

walk_line_iterator::walk_line_iterator(neutrino::point a, neutrino::point b, int width, int height) noexcept {
    const long long sdx = b.x < a.x ? -1 : 1;
    const long long sdy = b.y < a.y ? -1 : 1;
    const long long dx = sdx * (static_cast <long long>(b.x) - a.x) + 1;
    const long long dy = sdy * (static_cast <long long>(b.y) - a.y) + 1;
    m_across = dx >= dy;
    m_along = m_across ? dx : dy;
    m_other = m_across ? dy : dx;
    m_step_along = m_across ? sdx : sdy;
    m_step_other = m_across ? sdy : sdx;
    const long long a1 = m_across ? a.x : a.y;
    const long long o1 = m_across ? a.y : a.x;
    // The steps k at which a1 + m_step_along · k is on the screen: from the first to the one after the last
    const long long extent = m_across ? width : height;
    const long long first = std::max(m_step_along > 0 ? -a1 : a1 - extent + 1, 0LL);
    m_last = std::min(m_step_along > 0 ? extent - a1 : a1 + 1, m_along);
    if (first >= m_last) {
        done_ = true;
        return;
    }
    // first and m_other are at most 2^31 and 2^32 + 1, so their product fits 64 unsigned bits
    const auto moved = static_cast <unsigned long long>(first) * static_cast <unsigned long long>(m_other);
    m_error = static_cast <long long>(moved % static_cast <unsigned long long>(m_along));
    m_a = a1 + m_step_along * first;
    m_o = o1 + m_step_other * static_cast <long long>(moved / static_cast <unsigned long long>(m_along));
    m_k = first;
}

euler::dda::pixel <int> walk_line_iterator::operator*() const noexcept {
    const auto a = static_cast <int>(m_a);
    const auto o = static_cast <int>(m_o);
    return m_across ? euler::dda::pixel <int>{{a, o}} : euler::dda::pixel <int>{{o, a}};
}

walk_line_iterator& walk_line_iterator::operator++() noexcept {
    m_error += m_other;
    if (m_error >= m_along) {
        m_error -= m_along;
        m_o += m_step_other;
    }
    m_a += m_step_along;
    done_ = ++m_k >= m_last;
    return *this;
}

wrapped_line_iterator::wrapped_line_iterator(neutrino::point a, neutrino::point b) noexcept {
    auto xa = static_cast <std::uint16_t>(a.x);
    auto ya = static_cast <std::uint16_t>(a.y);
    auto xb = static_cast <std::uint16_t>(b.x);
    auto yb = static_cast <std::uint16_t>(b.y);
    if (ya > yb) {
        std::swap(xa, xb);
        std::swap(ya, yb);
    }
    m_dy = yb - ya;
    const auto across = static_cast <std::int16_t>(xb - xa);
    m_dx = across < 0 ? -across : across;
    m_step = across < 0 ? -1 : 1;
    m_at = static_cast <std::uint16_t>(ya * screen_width + xa);
    if (m_dy == 0) {
        m_shape = shape::across;
    } else if (m_dx == 0) {
        m_shape = shape::down;
    } else {
        m_shape = m_dx > m_dy ? shape::shallow : shape::steep;
        m_error = m_shape == shape::shallow ? m_dx : m_dy;
    }
}

wrapped_line_iterator& wrapped_line_iterator::operator++() noexcept {
    const auto move = [this](int by) { m_at = static_cast <std::uint16_t>(m_at + by); };
    switch (m_shape) {
        case shape::across:
            move(m_step);
            done_ = ++m_n > m_dx;
            break;
        case shape::down:
            move(screen_width);
            done_ = ++m_n > m_dy;
            break;
        case shape::shallow:
            // Each step: the error term falls, the pixel, then the moves
            if (m_first) {
                m_first = false;
            } else {
                move(m_step);
                if (m_error < 0) {
                    m_error += m_dx;
                    move(screen_width);
                }
                if (++m_n > m_dx) {
                    done_ = true;
                    break;
                }
            }
            m_error -= m_dy + 1;
            break;
        case shape::steep:
            // Each step: down a row, the error term falls, the pixel, then x's move
            if (m_first) {
                m_first = false;
            } else {
                if (m_error < 0) {
                    m_error += m_dy;
                    move(m_step);
                }
                if (++m_n > m_dy) {
                    done_ = true;
                    break;
                }
            }
            move(screen_width);
            m_error -= m_dx + 1;
            break;
    }
    return *this;
}

bresenham_line_iterator::bresenham_line_iterator(neutrino::point a, neutrino::point b) noexcept
    : m_x(a.x), m_y(a.y), m_end_x(b.x), m_end_y(b.y), m_dx(std::abs(b.x - a.x)), m_dy(-std::abs(b.y - a.y)),
      m_step_x(a.x < b.x ? 1 : -1), m_step_y(a.y < b.y ? 1 : -1), m_error(m_dx + m_dy) {
}

bresenham_line_iterator& bresenham_line_iterator::operator++() noexcept {
    if (m_x == m_end_x && m_y == m_end_y) {
        done_ = true;
        return *this;
    }
    const int e2 = 2 * m_error;
    if (e2 >= m_dy) {
        m_error += m_dy;
        m_x += m_step_x;
    }
    if (e2 <= m_dx) {
        m_error += m_dx;
        m_y += m_step_y;
    }
    return *this;
}

accumulator_line_iterator::accumulator_line_iterator(neutrino::point a, neutrino::point b) noexcept
    : m_x(a.x), m_y(a.y), m_length_x(std::abs(b.x - a.x)), m_length_y(std::abs(b.y - a.y)),
      m_longer(std::max(m_length_x, m_length_y)), m_step_x(a.x < b.x ? 1 : -1), m_step_y(a.y < b.y ? 1 : -1) {
}

accumulator_line_iterator& accumulator_line_iterator::operator++() noexcept {
    while (m_steps <= m_longer) {
        ++m_steps;
        m_sum_x += m_length_x;
        m_sum_y += m_length_y;
        bool moved = false;
        if (m_sum_x > m_longer) {
            m_sum_x -= m_longer;
            m_x += m_step_x;
            moved = true;
        }
        if (m_sum_y > m_longer) {
            m_sum_y -= m_longer;
            m_y += m_step_y;
            moved = true;
        }
        if (moved) {
            return *this;
        }
    }
    done_ = true;
    return *this;
}

void draw_point_wrapped(std::span <std::uint8_t> buffer, int x, int y, std::uint8_t color) noexcept {
    if (y < 0 || y >= height) {
        return;
    }
    const long long at = static_cast <long long>(y) * width + x;
    if (at >= 0 && static_cast <unsigned long long>(at) < buffer.size()) {
        buffer[static_cast <std::size_t>(at)] = color;
    }
}

void draw_line(std::span <std::uint8_t> buffer, int x1, int y1, int x2, int y2, std::uint8_t color,
               int buffer_width, int buffer_height) {
    check_screen_buffer(buffer, buffer_width, buffer_height, "draw_line");
    for (const auto p : walk_line_pixels({x1, y1}, {x2, y2}, buffer_width, buffer_height)) {
        if (p.x() >= 0 && p.x() < buffer_width && p.y() >= 0 && p.y() < buffer_height) {
            buffer[static_cast <std::size_t>(p.y() * buffer_width + p.x())] = color;
        }
    }
}

} // namespace demoscene
