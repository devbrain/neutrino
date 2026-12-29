#include "bas_program.hh"
#include "turbo_pascal_real.hh"

#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include <array>
#include <cstdint>
#include <span>

namespace demoscene {

namespace {

using entry = std::array <std::uint8_t, 3>;

std::uint8_t six_bits(int value) {
    return static_cast <std::uint8_t>(value & 0x3f);
}

} // namespace

bas_program::bas_program()
    : mode13h_program(before_frame::keep) {
    setvideo();
}

void bas_program::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        m_key = true;
    }
    mode13h_program::update(dt, in);
}

void bas_program::frame() {
    m_now = m_elapsed == 0 ? 0 : m_elapsed - 1;
    m_delayed = 0;
    if (!m_runner.run_retrace()) {
        // The run ended in this retrace (or none has started): the next starts in it.
        m_retraces = 0;
        m_seed = 0;
        clearkeybuf();
        m_runner.start(run());
        m_runner.run_retrace();
    }
    ++m_retraces;
    ++m_elapsed;
}

void bas_program::setvideo() {
    std::ranges::fill(virtual_screen(), std::uint8_t{0});
    set_max_scan_line(1);
    const neutrino::palette bios = neutrino::vga_palette();
    for (std::size_t i = 0; i < m_dac.size(); ++i) {
        const auto c = bios.get_color(i);
        setrgb(static_cast <std::uint8_t>(i), c.r >> 2, c.g >> 2, c.b >> 2);
    }
}

void bas_program::displaypic(int x, int y, std::span <const std::uint8_t> pic, int w, int h) {
    if (x < 0 || y < 0 || w < 0 || h < 0 || x + w > screen_width || y + h > screen_height ||
        pic.size() < static_cast <std::size_t>(w) * static_cast <std::size_t>(h)) {
        throw std::out_of_range("displaypic: the picture does not fit the screen");
    }
    const auto screen = virtual_screen();
    for (int row = 0; row < h; ++row) {
        std::memcpy(screen.data() + static_cast <std::size_t>((y + row) * screen_width + x),
                    pic.data() + static_cast <std::size_t>(row) * static_cast <std::size_t>(w),
                    static_cast <std::size_t>(w));
    }
}

void bas_program::cls(std::span <std::uint8_t> dest) noexcept {
    std::ranges::fill(dest, std::uint8_t{0});
}

void bas_program::flip(std::span <const std::uint8_t> from, std::span <std::uint8_t> to) {
    if (to.size() < from.size()) {
        throw std::out_of_range("flip: the destination is shorter than the source");
    }
    std::ranges::copy(from, to.begin());
}

void bas_program::movesprabs(sprite_rec& sprite, int x, int y) noexcept {
    sprite.xpos = x;
    sprite.ypos = y;
}

namespace {

void check_sprite_place(int x, int y, const bas_program::sprite_rec& sprite, std::size_t size, const char* what) {
    if (x < 0 || y < 0 || sprite.xsize < 0 || sprite.ysize < 0 || x + sprite.xsize > screen_width ||
        static_cast <std::size_t>(y + sprite.ysize) * screen_width > size) {
        throw std::out_of_range(std::string(what) + ": the sprite is not on the screen");
    }
}

} // namespace

void bas_program::putback(std::span <const std::uint8_t> from, std::span <std::uint8_t> to,
                          const sprite_rec& sprite) {
    check_sprite_place(sprite.px, sprite.py, sprite, std::min(from.size(), to.size()), "putback");
    for (int row = 0; row < sprite.ysize; ++row) {
        const auto at = static_cast <std::size_t>((sprite.py + row) * screen_width + sprite.px);
        std::copy_n(from.begin() + static_cast <std::ptrdiff_t>(at), sprite.xsize,
                    to.begin() + static_cast <std::ptrdiff_t>(at));
    }
}

void bas_program::putsprite(sprite_rec& sprite, std::span <std::uint8_t> dest) {
    check_sprite_place(sprite.xpos, sprite.ypos, sprite, dest.size(), "putsprite");
    if (sprite.buf.size() < static_cast <std::size_t>(sprite.xsize) * static_cast <std::size_t>(sprite.ysize)) {
        throw std::out_of_range("putsprite: the sprite's picture is shorter than its size");
    }
    for (int row = 0; row < sprite.ysize; ++row) {
        for (int column = 0; column < sprite.xsize; ++column) {
            const std::uint8_t c = sprite.buf[static_cast <std::size_t>(row * sprite.xsize + column)];
            if (c == sprite.seethru) {
                continue;
            }
            const int at = (sprite.ypos + row) * screen_width + sprite.xpos + column;
            std::uint8_t& to = dest[static_cast <std::size_t>(at)];
            to = sprite.transparant ? static_cast <std::uint8_t>(to | c) : c;
        }
    }
    sprite.px = sprite.xpos;
    sprite.py = sprite.ypos;
}

void bas_program::vga_fill(std::span <std::uint8_t> dest, int x1, int y1, int x2, int y2, std::uint8_t color) {
    if (x1 < 0 || x2 < x1 || x2 >= screen_width || y1 < 0 || y2 < y1 ||
        static_cast <std::size_t>(y2 + 1) * screen_width > dest.size()) {
        throw std::out_of_range("vga_fill: the rectangle is not on the screen");
    }
    for (int y = y1; y <= y2; ++y) {
        std::fill_n(dest.begin() + y * screen_width + x1, x2 - x1 + 1, color);
    }
}

void bas_program::scalepic(std::span <const std::uint8_t> pic, int w, int h, int x1, int y1, int x2, int y2,
                           std::span <std::uint8_t> dest) {
    namespace tp = turbo_pascal;
    if (w <= 0 || h <= 0) {
        throw std::out_of_range("scalepic: a picture of no pixels");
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
        throw std::out_of_range("scalepic: the rectangle is not on the screen");
    }
    // The steps through the picture between a column and the next, and a row and the next: a
    // row's steps add up to the picture's width, or to 320 where the rectangle is clipped.
    const tp::real rx = tp::software_quotient(static_cast <std::uint32_t>(w), static_cast <std::uint32_t>(dx));
    const tp::real ry = tp::software_quotient(static_cast <std::uint32_t>(h), static_cast <std::uint32_t>(dy));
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
        row_step[static_cast <std::size_t>(j)] = (at(j + 1, ry) - at(j, ry) - 1) * w + clipped;
    }
    const std::int64_t next_row = ydir * screen_width - xdir * (xmax + 1);
    std::int64_t to = static_cast <std::int64_t>(y1) * screen_width + x1;
    std::int64_t from = 0;
    for (int j = 0; j <= ymax; ++j) {
        for (int i = 0; i <= xmax; ++i) {
            if (from < 0 || static_cast <std::size_t>(from) >= pic.size()) {
                throw std::out_of_range("scalepic: the picture is shorter than its pixels read");
            }
            dest[static_cast <std::size_t>(to)] = pic[static_cast <std::size_t>(from)];
            to += xdir;
            from += column_step[static_cast <std::size_t>(i)];
        }
        to += next_row;
        from += row_step[static_cast <std::size_t>(j)];
    }
}

void bas_program::setpal(const pal_type& pal) {
    for (std::size_t i = 0; i < pal.size(); ++i) {
        setrgb(static_cast <std::uint8_t>(i), pal[i][0], pal[i][1], pal[i][2]);
    }
}

bas_program::pal_type bas_program::getpal() const {
    return m_dac;
}

void bas_program::clearpal() {
    setpal(pal_type{});
}

void bas_program::setrgb(std::uint8_t index, int r, int g, int b) {
    m_dac[index] = {six_bits(r), six_bits(g), six_bits(b)};
    set_dac(index, r, g, b);
}

void bas_program::cyclepal(std::uint8_t start, std::uint8_t end, int dir) {
    pal_type pal = getpal();
    if (dir > 0) {
        const entry last = pal[end];
        for (int i = end - 1; i >= start; --i) {
            pal[static_cast <std::size_t>(i) + 1] = pal[static_cast <std::size_t>(i)];
        }
        pal[start] = last;
    } else {
        const entry first = pal[start];
        for (int i = start; i < end; ++i) {
            pal[static_cast <std::size_t>(i)] = pal[static_cast <std::size_t>(i) + 1];
        }
        pal[end] = first;
    }
    setpal(pal);
}

retrace_task bas_program::fadeup(pal_type pal) {
    pal_type out{};
    for (int k = 1; k <= 64; ++k) {
        for (std::size_t i = 0; i < pal.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) {
                out[i][c] = static_cast <std::uint8_t>(pal[i][c] * k / 64);
            }
        }
        co_await vretrace();
        setpal(out);
    }
}

retrace_task bas_program::fadedown() {
    const pal_type from = getpal();
    pal_type out{};
    for (int k = 63; k >= 0; --k) {
        for (std::size_t i = 0; i < from.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) {
                out[i][c] = static_cast <std::uint8_t>(from[i][c] * k / 64);
            }
        }
        co_await vretrace();
        setpal(out);
    }
}

retrace_task bas_program::fademax() {
    const pal_type from = getpal();
    pal_type out{};
    for (int k = 1; k <= 64; ++k) {
        for (std::size_t i = 0; i < from.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) {
                out[i][c] = static_cast <std::uint8_t>((63 - from[i][c]) * k / 64 + from[i][c]);
            }
        }
        co_await vretrace();
        setpal(out);
    }
}

retrace_task bas_program::fadepal(pal_type pal) {
    const pal_type from = getpal();
    pal_type out{};
    for (int k = 63; k >= 0; --k) {
        for (std::size_t i = 0; i < pal.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) {
                const int difference = from[i][c] - pal[i][c];
                out[i][c] = static_cast <std::uint8_t>(difference * k / 64 + pal[i][c]);
            }
        }
        co_await vretrace();
        setpal(out);
    }
}

void bas_program::randomize() noexcept {
    constexpr std::uint64_t per_second = retrace_clock::vga_per_second;
    const std::uint64_t seconds = m_now / per_second;
    const std::uint64_t hundredths = m_now % per_second * 100 / per_second;
    const std::uint64_t minutes = seconds / 60;
    const std::uint64_t hour = (12 + minutes / 60) % 24;
    const auto cx = static_cast <std::uint32_t>(hour << 8 | minutes % 60);
    const auto dx = static_cast <std::uint32_t>((seconds % 60) << 8 | hundredths);
    m_seed = dx << 16 | cx;
}

int bas_program::random(std::uint16_t range) noexcept {
    m_seed = m_seed * 134775813u + 1u;
    return static_cast <int>(static_cast <std::uint64_t>(m_seed) * range >> 32);
}

retrace_task bas_program::delay(int milliseconds) {
    constexpr int frame = 1000;
    const int units = m_delayed + std::max(milliseconds, 0) * static_cast <int>(retrace_clock::vga_per_second);
    for (int i = 0; i < units / frame; ++i) {
        co_await vretrace();
    }
    m_delayed = units % frame;
}

retrace_task bas_program::waitkey(int seconds) {
    constexpr std::uint64_t per_second = retrace_clock::vga_per_second;
    const auto called_in = static_cast <std::int64_t>(m_now / per_second);
    const std::int64_t until = (called_in + seconds + 1) * static_cast <std::int64_t>(per_second);
    const auto time_passed = [&] {
        return seconds != 0 && static_cast <std::int64_t>(m_elapsed) >= until;
    };
    bool waited = false;
    while (!keypressed() && !time_passed()) {
        co_await vretrace();
        waited = true;
    }
    if (waited && !keypressed()) {
        m_now = static_cast <std::uint64_t>(until);   // it went on as the second turned
    }
    clearkeybuf();
}

} // namespace demoscene
