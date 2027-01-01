#include "screen.hh"

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/image/palette_builder.hh>
#include <neutrino/video/with_blocks.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>

namespace demoscene {

namespace {

// The palette oldskewlish's x86 framework sets in SetVGAMode: its own, not the BIOS's
constexpr std::array <neutrino::color, 256> oldskewlish_palette{{
    {0x00, 0x00, 0x00}, {0x00, 0x02, 0xaa}, {0x14, 0xaa, 0x00}, {0x00, 0xaa, 0xaa}, {0xaa, 0x00, 0x03},
    {0xaa, 0x00, 0xaa}, {0xaa, 0x55, 0x00}, {0xaa, 0xaa, 0xaa}, {0x55, 0x55, 0x55}, {0x55, 0x55, 0xff},
    {0x55, 0xff, 0x55}, {0x55, 0xff, 0xff}, {0xff, 0x55, 0x55}, {0xfd, 0x55, 0xff}, {0xff, 0xff, 0x55},
    {0xff, 0xff, 0xff}, {0x00, 0x00, 0x00}, {0x10, 0x10, 0x10}, {0x20, 0x20, 0x20}, {0x35, 0x35, 0x35},
    {0x45, 0x45, 0x45}, {0x55, 0x55, 0x55}, {0x65, 0x65, 0x65}, {0x75, 0x75, 0x75}, {0x8a, 0x8a, 0x8a},
    {0x9a, 0x9a, 0x9a}, {0xaa, 0xaa, 0xaa}, {0xba, 0xba, 0xba}, {0xca, 0xca, 0xca}, {0xdf, 0xdf, 0xdf},
    {0xef, 0xef, 0xef}, {0xff, 0xff, 0xff}, {0x00, 0x04, 0xff}, {0x41, 0x04, 0xff}, {0x82, 0x03, 0xff},
    {0xbe, 0x02, 0xff}, {0xfd, 0x00, 0xff}, {0xfe, 0x00, 0xbe}, {0xff, 0x00, 0x82}, {0xff, 0x00, 0x41},
    {0xff, 0x00, 0x08}, {0xff, 0x41, 0x05}, {0xff, 0x82, 0x00}, {0xff, 0xbe, 0x00}, {0xff, 0xff, 0x00},
    {0xbe, 0xff, 0x00}, {0x82, 0xff, 0x00}, {0x41, 0xff, 0x01}, {0x24, 0xff, 0x00}, {0x22, 0xff, 0x42},
    {0x1d, 0xff, 0x82}, {0x12, 0xff, 0xbe}, {0x00, 0xff, 0xff}, {0x00, 0xbe, 0xff}, {0x01, 0x82, 0xff},
    {0x00, 0x41, 0xff}, {0x82, 0x82, 0xff}, {0x9e, 0x82, 0xff}, {0xbe, 0x82, 0xff}, {0xdf, 0x82, 0xff},
    {0xfd, 0x82, 0xff}, {0xfe, 0x82, 0xdf}, {0xff, 0x82, 0xbe}, {0xff, 0x82, 0x9e}, {0xff, 0x82, 0x82},
    {0xff, 0x9e, 0x82}, {0xff, 0xbe, 0x82}, {0xff, 0xdf, 0x82}, {0xff, 0xff, 0x82}, {0xdf, 0xff, 0x82},
    {0xbe, 0xff, 0x82}, {0x9e, 0xff, 0x82}, {0x82, 0xff, 0x82}, {0x82, 0xff, 0x9e}, {0x82, 0xff, 0xbe},
    {0x82, 0xff, 0xdf}, {0x82, 0xff, 0xff}, {0x82, 0xdf, 0xff}, {0x82, 0xbe, 0xff}, {0x82, 0x9e, 0xff},
    {0xba, 0xba, 0xff}, {0xca, 0xba, 0xff}, {0xdf, 0xba, 0xff}, {0xef, 0xba, 0xff}, {0xfe, 0xba, 0xff},
    {0xfe, 0xba, 0xef}, {0xff, 0xba, 0xdf}, {0xff, 0xba, 0xca}, {0xff, 0xba, 0xba}, {0xff, 0xca, 0xba},
    {0xff, 0xdf, 0xba}, {0xff, 0xef, 0xba}, {0xff, 0xff, 0xba}, {0xef, 0xff, 0xba}, {0xdf, 0xff, 0xba},
    {0xca, 0xff, 0xbb}, {0xba, 0xff, 0xba}, {0xba, 0xff, 0xca}, {0xba, 0xff, 0xdf}, {0xba, 0xff, 0xef},
    {0xba, 0xff, 0xff}, {0xba, 0xef, 0xff}, {0xba, 0xdf, 0xff}, {0xba, 0xca, 0xff}, {0x01, 0x01, 0x71},
    {0x1c, 0x01, 0x71}, {0x39, 0x01, 0x71}, {0x55, 0x00, 0x71}, {0x71, 0x00, 0x71}, {0x71, 0x00, 0x55},
    {0x71, 0x00, 0x39}, {0x71, 0x00, 0x1c}, {0x71, 0x00, 0x01}, {0x71, 0x1c, 0x01}, {0x71, 0x39, 0x00},
    {0x71, 0x55, 0x00}, {0x71, 0x71, 0x00}, {0x55, 0x71, 0x00}, {0x39, 0x71, 0x00}, {0x1c, 0x71, 0x00},
    {0x09, 0x71, 0x00}, {0x09, 0x71, 0x1c}, {0x06, 0x71, 0x39}, {0x03, 0x71, 0x55}, {0x00, 0x71, 0x71},
    {0x00, 0x55, 0x71}, {0x00, 0x39, 0x71}, {0x00, 0x1c, 0x71}, {0x39, 0x39, 0x71}, {0x45, 0x39, 0x71},
    {0x55, 0x39, 0x71}, {0x61, 0x39, 0x71}, {0x71, 0x39, 0x71}, {0x71, 0x39, 0x61}, {0x71, 0x39, 0x55},
    {0x71, 0x39, 0x45}, {0x71, 0x39, 0x39}, {0x71, 0x45, 0x39}, {0x71, 0x55, 0x39}, {0x71, 0x61, 0x39},
    {0x71, 0x71, 0x39}, {0x61, 0x71, 0x39}, {0x55, 0x71, 0x39}, {0x45, 0x71, 0x3a}, {0x39, 0x71, 0x39},
    {0x39, 0x71, 0x45}, {0x39, 0x71, 0x55}, {0x39, 0x71, 0x61}, {0x39, 0x71, 0x71}, {0x39, 0x61, 0x71},
    {0x39, 0x55, 0x71}, {0x39, 0x45, 0x72}, {0x51, 0x51, 0x71}, {0x59, 0x51, 0x71}, {0x61, 0x51, 0x71},
    {0x69, 0x51, 0x71}, {0x71, 0x51, 0x71}, {0x71, 0x51, 0x69}, {0x71, 0x51, 0x61}, {0x71, 0x51, 0x59},
    {0x71, 0x51, 0x51}, {0x71, 0x59, 0x51}, {0x71, 0x61, 0x51}, {0x71, 0x69, 0x51}, {0x71, 0x71, 0x51},
    {0x69, 0x71, 0x51}, {0x61, 0x71, 0x51}, {0x59, 0x71, 0x51}, {0x51, 0x71, 0x51}, {0x51, 0x71, 0x5a},
    {0x51, 0x71, 0x61}, {0x51, 0x71, 0x69}, {0x51, 0x71, 0x71}, {0x51, 0x69, 0x71}, {0x51, 0x61, 0x71},
    {0x51, 0x59, 0x71}, {0x00, 0x00, 0x42}, {0x11, 0x00, 0x41}, {0x20, 0x00, 0x41}, {0x31, 0x00, 0x41},
    {0x41, 0x00, 0x41}, {0x41, 0x00, 0x32}, {0x41, 0x00, 0x20}, {0x41, 0x00, 0x10}, {0x41, 0x00, 0x00},
    {0x41, 0x10, 0x00}, {0x41, 0x20, 0x00}, {0x41, 0x31, 0x00}, {0x41, 0x41, 0x00}, {0x31, 0x41, 0x00},
    {0x20, 0x41, 0x00}, {0x10, 0x41, 0x00}, {0x03, 0x41, 0x00}, {0x03, 0x41, 0x10}, {0x02, 0x41, 0x20},
    {0x01, 0x41, 0x31}, {0x00, 0x41, 0x41}, {0x00, 0x31, 0x41}, {0x00, 0x20, 0x41}, {0x00, 0x10, 0x41},
    {0x20, 0x20, 0x41}, {0x28, 0x20, 0x41}, {0x31, 0x20, 0x41}, {0x39, 0x20, 0x41}, {0x41, 0x20, 0x41},
    {0x41, 0x20, 0x39}, {0x41, 0x20, 0x31}, {0x41, 0x20, 0x28}, {0x41, 0x20, 0x20}, {0x41, 0x28, 0x20},
    {0x41, 0x31, 0x20}, {0x41, 0x39, 0x21}, {0x41, 0x41, 0x20}, {0x39, 0x41, 0x20}, {0x31, 0x41, 0x20},
    {0x28, 0x41, 0x20}, {0x20, 0x41, 0x20}, {0x20, 0x41, 0x28}, {0x20, 0x41, 0x31}, {0x20, 0x41, 0x39},
    {0x20, 0x41, 0x41}, {0x20, 0x39, 0x41}, {0x20, 0x31, 0x41}, {0x20, 0x28, 0x41}, {0x2d, 0x2d, 0x41},
    {0x31, 0x2d, 0x41}, {0x35, 0x2d, 0x41}, {0x3d, 0x2d, 0x41}, {0x41, 0x2d, 0x41}, {0x41, 0x2d, 0x3d},
    {0x41, 0x2d, 0x35}, {0x41, 0x2d, 0x31}, {0x41, 0x2d, 0x2d}, {0x41, 0x31, 0x2d}, {0x41, 0x35, 0x2d},
    {0x41, 0x3d, 0x2d}, {0x41, 0x41, 0x2d}, {0x3d, 0x41, 0x2d}, {0x35, 0x41, 0x2d}, {0x31, 0x41, 0x2d},
    {0x2d, 0x41, 0x2d}, {0x2d, 0x41, 0x31}, {0x2d, 0x41, 0x35}, {0x2d, 0x41, 0x3d}, {0x2d, 0x41, 0x41},
    {0x2d, 0x3d, 0x41}, {0x2d, 0x35, 0x41}, {0x2d, 0x31, 0x41}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00},
}};

neutrino::palette start(start_palette p) {
    switch (p) {
    case start_palette::bios:
        return neutrino::vga_palette();
    case start_palette::black:
        return std::move(neutrino::palette_builder(256)).build();
    case start_palette::oldskewlish: {
        neutrino::palette_builder b(256);
        for (std::size_t i = 0; i < oldskewlish_palette.size(); ++i) {
            b.set(static_cast <int>(i), oldskewlish_palette[i]);
        }
        return std::move(b).build();
    }
    }
    throw std::invalid_argument("screen: no such start palette");
}

// Whether the CRTC's maximum scan line @p value suits @p d: its low five bits, and rows that start
// where the picture's rows do.
bool scan_line_fits(const display& d, int value) {
    const int per_row = d.scanlines / d.shown.height;
    return value >= 0 && value <= 31 && (value + 1) % per_row == 0;
}

void check_entry(int index) {
    if (index < 0 || index > 255) {
        throw std::out_of_range("screen: no palette entry " + std::to_string(index));
    }
}

void check_run(int first, std::size_t count) {
    if (first < 0 || static_cast <std::size_t>(first) + count > 256) {
        throw std::out_of_range("screen: no run of " + std::to_string(count) + " palette entries from " +
                                std::to_string(first));
    }
}

} // namespace

screen screen::create(const display& d) {
    if (d.size.width <= 0 || d.size.height <= 0 || d.shown.width <= 0 || d.shown.height <= 0 ||
        d.shown.width % d.size.width != 0 || d.scanlines < d.shown.height || d.scanlines % d.shown.height != 0) {
        throw std::invalid_argument("screen: a display whose picture is not a whole number of its pixels");
    }
    if (!scan_line_fits(d, d.max_scan_line)) {
        throw std::invalid_argument("screen: a display whose maximum scan line " + std::to_string(d.max_scan_line) +
                                    " is not 0 to 31, or its rows start partway down a row of the picture");
    }
    if (d.per_second <= 0) {
        throw std::invalid_argument("screen: a display with no retraces a second");
    }
    return {d, neutrino::indexed_canvas::create(d.shown, start(d.palette))};
}

screen::screen(screen&& other) noexcept
    : m_display(other.m_display),
      m_pixels(std::move(other.m_pixels)),
      m_canvas(std::move(other.m_canvas)),
      m_row_scanlines(other.m_row_scanlines),
      m_start_address(other.m_start_address),
      m_line_compare(other.m_line_compare),
      m_offset(other.m_offset),
      m_retrace(std::move(other.m_retrace)) {
    other.m_pixels.clear();
    other.m_display.size = {0, 0};
}

screen& screen::operator=(screen&& other) noexcept {
    if (this != &other) {
        m_display = other.m_display;
        m_pixels = std::move(other.m_pixels);
        m_canvas = std::move(other.m_canvas);
        m_row_scanlines = other.m_row_scanlines;
        m_start_address = other.m_start_address;
        m_line_compare = other.m_line_compare;
        m_offset = other.m_offset;
        m_retrace = std::move(other.m_retrace);
        other.m_pixels.clear();
        other.m_display.size = {0, 0};
    }
    return *this;
}

screen::screen(const display& d, neutrino::indexed_canvas canvas)
    : m_display(d),
      m_pixels(static_cast <std::size_t>(d.size.width) * static_cast <std::size_t>(d.size.height), 0),
      m_canvas(std::move(canvas)),
      m_row_scanlines(d.max_scan_line + 1),
      m_offset(d.size.width) {}

std::span <std::uint8_t> screen::row(int y) {
    if (y < 0 || y >= height()) {
        throw std::out_of_range("screen: no row " + std::to_string(y));
    }
    return std::span <std::uint8_t>(m_pixels).subspan(static_cast <std::size_t>(y) * static_cast <std::size_t>(width()),
                                                      static_cast <std::size_t>(width()));
}

std::span <const std::uint8_t> screen::row(int y) const {
    return const_cast <screen&>(*this).row(y);
}

void screen::clear(std::uint8_t c) noexcept {
    std::ranges::fill(m_pixels, c);
}

void screen::draw_point(int x, int y, std::uint8_t c) noexcept {
    if (x >= 0 && y >= 0 && x < width() && y < height()) {
        m_pixels[static_cast <std::size_t>(y) * static_cast <std::size_t>(width()) + static_cast <std::size_t>(x)] = c;
    }
}

std::uint8_t screen::get_index(int x, int y) const noexcept {
    if (x < 0 || y < 0 || x >= width() || y >= height()) {
        return 0;
    }
    return m_pixels[static_cast <std::size_t>(y) * static_cast <std::size_t>(width()) + static_cast <std::size_t>(x)];
}

void screen::set_palette_color(int index, const neutrino::color& c) {
    check_entry(index);
    m_canvas.set_palette_color(index, c);
}

void screen::set_palette_color(int index, dac_color c) {
    check_entry(index);
    if (m_display.scale == dac_scale::vga) {
        m_canvas.set_palette_color(index, neutrino::from_vga6(c.r, c.g, c.b));
    } else {
        const auto up = [](std::uint8_t v) { return static_cast <std::uint8_t>(v << 2); };
        m_canvas.set_palette_color(index, neutrino::color(up(c.r), up(c.g), up(c.b)));
    }
}

void screen::set_palette(int first, std::span <const neutrino::color> colors) {
    check_run(first, colors.size());
    for (std::size_t i = 0; i < colors.size(); ++i) {
        m_canvas.set_palette_color(first + static_cast <int>(i), colors[i]);
    }
}

void screen::set_palette(int first, std::span <const dac_color> colors) {
    check_run(first, colors.size());
    for (std::size_t i = 0; i < colors.size(); ++i) {
        set_palette_color(first + static_cast <int>(i), colors[i]);
    }
}

void screen::set_palette(const neutrino::palette& pal) {
    m_canvas.set_palette(pal);
}

neutrino::color screen::get_palette_color(int index) const {
    check_entry(index);
    return m_canvas.get_palette_color(index);
}

void screen::set_max_scan_line(int value) {
    if (!scan_line_fits(m_display, value)) {
        throw std::invalid_argument("set_max_scan_line: " + std::to_string(value) +
                                    " is not 0 to 31, or its rows start partway down a row of the picture");
    }
    m_row_scanlines = value + 1;
}

void screen::set_start_address(int pixel) {
    if (pixel < 0 || static_cast <std::size_t>(pixel) >= m_pixels.size()) {
        throw std::out_of_range("set_start_address: pixel " + std::to_string(pixel) + " outside memory");
    }
    m_start_address = pixel;
}

void screen::set_line_compare(int scanline) {
    if (scanline < 0 || scanline > 1023) {
        throw std::out_of_range("set_line_compare: " + std::to_string(scanline) + " is not 0 to 1023");
    }
    m_line_compare = scanline;
}

void screen::set_offset(int pixels) {
    if (pixels < 0) {
        throw std::out_of_range("set_offset: " + std::to_string(pixels) + " pixels");
    }
    m_offset = pixels;
}

void screen::on_horizontal_retrace(retrace_hook hook) {
    m_retrace = std::move(hook);
}

void screen::scan_out() {
    const auto across = static_cast <std::size_t>(m_display.shown.width / width());
    const int per_row = m_display.scanlines / m_display.shown.height;
    const auto w = static_cast <std::size_t>(width());
    // The rows from the start address, each the offset on from the one before at its first
    // scanline; after the line compare from memory's first pixel, the rows counted again from 0
    std::size_t from = static_cast <std::size_t>(m_start_address);
    int row_line = 0;                       // the scanline's line of its row
    WITH_PIXELS(m_canvas, px) {
        for (int scanline = 0; scanline < m_display.scanlines; ++scanline) {
            if (m_retrace) {
                const retrace_hook hook = m_retrace;    // the hook may replace or remove itself
                hook(*this, scanline);
            }
            if (scanline == m_line_compare + 1) {
                from = 0;
                row_line = 0;
            } else if (scanline > 0 && ++row_line >= m_row_scanlines) {
                from += static_cast <std::size_t>(m_offset);
                row_line = 0;
            }
            // a picture row from its first scanline
            const int y = scanline / per_row;
            if (scanline % per_row != 0 || y >= m_display.shown.height) {
                continue;
            }
            const auto out = px.row(y);
            // the pixels in memory; past its end, entry 0
            const std::size_t count = from < m_pixels.size() ? std::min(w, m_pixels.size() - from) : 0;
            const std::uint8_t* in = count > 0 ? m_pixels.data() + from : m_pixels.data();
            if (across == 1) {
                std::memcpy(out.data(), in, count);
                std::fill(out.begin() + static_cast <std::ptrdiff_t>(count), out.end(), std::uint8_t{0});
            } else {
                for (std::size_t x = 0; x < out.size(); ++x) {
                    const std::size_t i = x / across;
                    out[x] = i < count ? in[i] : std::uint8_t{0};
                }
            }
        }
    }
}

void screen::present(const neutrino::rect& viewport) {
    if (m_pixels.empty()) {
        throw std::logic_error("screen: presented after it was moved from");
    }
    scan_out();
    if (m_display.fit == screen_fit::stretch) {
        m_canvas.present(viewport);
        return;
    }
    // 4:3 in the middle, as large as the viewport holds: bars at the sides of a wider viewport,
    // above and below a narrower one
    neutrino::rect at = viewport;
    if (viewport.w * 3 >= viewport.h * 4) {
        at.w = viewport.h * 4 / 3;
        at.x += (viewport.w - at.w) / 2;
    } else {
        at.h = viewport.w * 3 / 4;
        at.y += (viewport.h - at.h) / 2;
    }
    m_canvas.present(at);
}

} // namespace demoscene
