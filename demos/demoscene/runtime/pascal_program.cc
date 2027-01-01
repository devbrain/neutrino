#include "pascal_program.hh"
#include "turbo_pascal_real.hh"
#include "../raster/draw_picture.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace demoscene {

pascal_program::pascal_program(std::source_location made_in)
    : screen_effect(mode_13h, frame_start::keep, made_in) {
    set_mode_13h();
}

void pascal_program::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        m_key = true;
    }
    gallery_keys(in);
}

void pascal_program::gallery_keys(const neutrino::input_snapshot&) {}

void pascal_program::frame() {
    m_now = m_elapsed == 0 ? 0 : m_elapsed - 1;
    m_delayed = 0;
    if (!m_runner.run_retrace()) {
        // The run ended in this retrace (or none has started): the next starts in it.
        m_retraces = 0;
        m_random.set_seed(0);
        clear_keys();
        m_runner.start(run());
        m_runner.run_retrace();
    }
    ++m_retraces;
    ++m_elapsed;
}

void pascal_program::set_mode_13h() {
    screen().clear();
    screen().set_max_scan_line(1);
    screen().set_start_address(0);
    screen().set_line_compare(1023);
    screen().set_offset(screen().width());
    screen().set_palette(neutrino::vga_palette());
}

void pascal_program::draw_image(int x, int y, picture_view picture) {
    if (x < 0 || y < 0 || picture.width < 0 || picture.height < 0 || x + picture.width > screen_width ||
        y + picture.height > screen_height ||
        picture.pixels.size() < static_cast <std::size_t>(picture.width) * static_cast <std::size_t>(picture.height)) {
        throw std::out_of_range("draw_image: the picture does not fit the screen");
    }
    draw_picture(screen().pixels(), screen_width, x, y, picture);
}

void pascal_program::clear(std::span <std::uint8_t> dest) noexcept {
    std::ranges::fill(dest, std::uint8_t{0});
}

void pascal_program::flip(std::span <const std::uint8_t> from, std::span <std::uint8_t> to) {
    if (to.size() < from.size()) {
        throw std::out_of_range("flip: the destination is shorter than the source");
    }
    std::ranges::copy(from, to.begin());
}

namespace {

void check_sprite_place(int x, int y, const pascal_program::sprite& s, std::size_t size, const char* what) {
    if (x < 0 || y < 0 || s.width < 0 || s.height < 0 || x + s.width > screen_width ||
        static_cast <std::size_t>(y + s.height) * screen_width > size) {
        throw std::out_of_range(std::string(what) + ": the sprite is not on the screen");
    }
}

} // namespace

void pascal_program::erase_sprite(std::span <const std::uint8_t> from, std::span <std::uint8_t> to, const sprite& s) {
    check_sprite_place(s.last_x, s.last_y, s, std::min(from.size(), to.size()), "erase_sprite");
    copy_rect(to, from, screen_width, neutrino::rect{s.last_x, s.last_y, s.width, s.height});
}

void pascal_program::draw_sprite(sprite& s, std::span <std::uint8_t> dest) {
    check_sprite_place(s.x, s.y, s, dest.size(), "draw_sprite");
    if (s.pixels.size() < static_cast <std::size_t>(s.width) * static_cast <std::size_t>(s.height)) {
        throw std::out_of_range("draw_sprite: the sprite's picture is shorter than its size");
    }
    if (s.color_key < -1 || s.color_key > 255) {
        throw std::invalid_argument("draw_sprite: a colour key that is no colour, nor -1");
    }
    // With no key, or-ing in leaves out what or-ing the key 0 would: nothing changes there
    const bool keyed = s.color_key >= 0;
    const auto key = static_cast <std::uint8_t>(keyed ? s.color_key : 0);
    const picture_op op = s.or_into ? picture_op::or_keyed : keyed ? picture_op::keyed : picture_op::copy;
    draw_picture(dest, screen_width, s.x, s.y, picture_view{s.width, s.height, s.pixels}, {.op = op, .key = key});
    s.last_x = s.x;
    s.last_y = s.y;
}

void pascal_program::draw_rect_fill(std::span <std::uint8_t> dest, int x1, int y1, int x2, int y2, std::uint8_t color) {
    if (x1 < 0 || x2 < x1 || x2 >= screen_width || y1 < 0 || y2 < y1 ||
        static_cast <std::size_t>(y2 + 1) * screen_width > dest.size()) {
        throw std::out_of_range("draw_rect_fill: the rectangle is not on the screen");
    }
    for (int y = y1; y <= y2; ++y) {
        std::fill_n(dest.begin() + y * screen_width + x1, x2 - x1 + 1, color);
    }
}

void pascal_program::draw_image_scaled(picture_view picture, int x1, int y1, int x2, int y2,
                                       std::span <std::uint8_t> dest) {
    namespace tp = turbo_pascal;
    const int width = picture.width;
    const int height = picture.height;
    const std::span <const std::uint8_t> pixels = picture.pixels;
    if (width <= 0 || height <= 0) {
        throw std::out_of_range("draw_image_scaled: a picture of no pixels");
    }
    const int dx = std::abs(x2 - x1) + 1;
    const int dy = std::abs(y2 - y1) + 1;
    const int xmax = std::min(dx - 1, screen_width - 1);
    const int ymax = std::min(dy - 1, screen_height - 1);
    const int xdir = x2 > x1 ? 1 : -1;
    const int ydir = y2 > y1 ? 1 : -1;
    const int far_x = x1 + xdir * xmax;
    const int far_y = y1 + ydir * ymax;
    if (std::min(x1, far_x) < 0 || std::max(x1, far_x) >= screen_width || std::min(y1, far_y) < 0 ||
        std::max(y1, far_y) >= screen_height || dest.size() < screen_pixel_count) {
        throw std::out_of_range("draw_image_scaled: the rectangle is not on the screen");
    }
    // The steps through the picture between a column and the next, and a row and the next: a
    // row's steps add up to the picture's width, or to 320 where the rectangle is clipped.
    const tp::real rx = tp::software_quotient(static_cast <std::uint32_t>(width), static_cast <std::uint32_t>(dx));
    const tp::real ry = tp::software_quotient(static_cast <std::uint32_t>(height), static_cast <std::uint32_t>(dy));
    const auto at = [](int i, tp::real r) {
        return tp::software_rounded_product(static_cast <std::uint16_t>(i), r);
    };
    std::vector <std::int64_t> column_step(static_cast <std::size_t>(xmax) + 1);
    for (int i = 0; i <= xmax; ++i) {
        column_step[static_cast <std::size_t>(i)] = at(i + 1, rx) - at(i, rx);
    }
    const std::int64_t clipped = dx > screen_width - 1 ? screen_width - at(screen_width, rx) : 0;
    std::vector <std::int64_t> row_step(static_cast <std::size_t>(ymax) + 1);
    for (int j = 0; j <= ymax; ++j) {
        row_step[static_cast <std::size_t>(j)] = (at(j + 1, ry) - at(j, ry) - 1) * width + clipped;
    }
    const std::int64_t next_row = ydir * screen_width - xdir * (xmax + 1);
    std::int64_t to = static_cast <std::int64_t>(y1) * screen_width + x1;
    std::int64_t from = 0;
    for (int j = 0; j <= ymax; ++j) {
        for (int i = 0; i <= xmax; ++i) {
            if (from < 0 || static_cast <std::size_t>(from) >= pixels.size()) {
                throw std::out_of_range("draw_image_scaled: the picture is shorter than its pixels read");
            }
            dest[static_cast <std::size_t>(to)] = pixels[static_cast <std::size_t>(from)];
            to += xdir;
            from += column_step[static_cast <std::size_t>(i)];
        }
        to += next_row;
        from += row_step[static_cast <std::size_t>(j)];
    }
}

void pascal_program::set_palette(const palette& pal) {
    screen().set_palette(0, pal);
}

pascal_program::palette pascal_program::get_palette() const {
    palette pal{};
    for (std::size_t i = 0; i < pal.size(); ++i) {
        pal[i] = to_dac_color(screen().get_palette_color(static_cast <int>(i)));
    }
    return pal;
}

void pascal_program::clear_palette() {
    set_palette(palette{});
}

void pascal_program::cycle_palette(std::uint8_t first, std::uint8_t last, int dir) {
    palette pal = get_palette();
    if (dir > 0) {
        const dac_color turned = pal[last];
        for (int i = last - 1; i >= first; --i) {
            pal[static_cast <std::size_t>(i) + 1] = pal[static_cast <std::size_t>(i)];
        }
        pal[first] = turned;
    } else {
        const dac_color turned = pal[first];
        for (int i = first; i < last; ++i) {
            pal[static_cast <std::size_t>(i)] = pal[static_cast <std::size_t>(i) + 1];
        }
        pal[last] = turned;
    }
    set_palette(pal);
}

pascal_program::palette pascal_program::fade_step(const palette& from, const palette& to, int k) noexcept {
    palette out{};
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = fade_step(from[i], to[i], k);
    }
    return out;
}

retrace_task pascal_program::fade(palette from, palette to, int k_first, int k_last) {
    const int step = k_first <= k_last ? 1 : -1;
    for (int k = k_first;; k += step) {
        const palette out = fade_step(from, to, k);
        co_await wait_retrace();
        set_palette(out);
        if (k == k_last) {
            break;
        }
    }
}

retrace_task pascal_program::fade_in(palette pal) {
    co_await fade(palette{}, pal, 1, 64);
}

retrace_task pascal_program::fade_out() {
    co_await fade(palette{}, get_palette(), 63, 0);
}

retrace_task pascal_program::fade_to_white() {
    palette white{};
    white.fill(dac_color(63, 63, 63));
    co_await fade(get_palette(), white, 1, 64);
}

retrace_task pascal_program::fade_to(palette pal) {
    co_await fade(pal, get_palette(), 63, 0);
}

void pascal_program::randomize() noexcept {
    m_random.set_seed(turbo_pascal::randomize_seed(turbo_pascal::time_of_day_after(m_now)));
}

retrace_task pascal_program::delay(int milliseconds) {
    constexpr int frame = 1000;
    const int units = m_delayed + std::max(milliseconds, 0) * static_cast <int>(retrace_clock::vga_per_second);
    for (int i = 0; i < units / frame; ++i) {
        co_await wait_retrace();
    }
    m_delayed = units % frame;
}

retrace_task pascal_program::wait_key(int seconds) {
    constexpr std::uint64_t per_second = retrace_clock::vga_per_second;
    const auto called_in = static_cast <std::int64_t>(m_now / per_second);
    const std::int64_t until = (called_in + seconds + 1) * static_cast <std::int64_t>(per_second);
    const auto time_passed = [&] {
        return seconds != 0 && static_cast <std::int64_t>(m_elapsed) >= until;
    };
    bool waited = false;
    while (!key_pressed() && !time_passed()) {
        co_await wait_retrace();
        waited = true;
    }
    if (waited && !key_pressed()) {
        m_now = static_cast <std::uint64_t>(until);   // it went on as the second turned
    }
    clear_keys();
}

} // namespace demoscene
