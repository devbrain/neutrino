#include "bas_program.hh"

#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <stdexcept>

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
    m_now = m_retraces == 0 ? 0 : m_retraces - 1;
    if (!m_runner.run_retrace()) {
        // The run ended in this retrace (or none has started): the next starts in it.
        m_retraces = 0;
        m_now = 0;
        clearkeybuf();
        m_runner.start(run());
        m_runner.run_retrace();
    }
    ++m_retraces;
}

void bas_program::setvideo() {
    std::ranges::fill(virtual_screen(), std::uint8_t{0});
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

retrace_task bas_program::waitkey(int seconds) {
    constexpr std::uint64_t per_second = retrace_clock::vga_per_second;
    const auto called_in = static_cast <std::int64_t>(m_now / per_second);
    const std::int64_t until = (called_in + seconds + 1) * static_cast <std::int64_t>(per_second);
    const auto time_passed = [&] {
        return seconds != 0 && static_cast <std::int64_t>(m_retraces) >= until;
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
