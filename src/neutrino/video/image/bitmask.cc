//
// Created by igor on 04/07/2026.
//

#include <neutrino/video/image/bitmask.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>
#include <sdlpp/video/pixels.hh>

namespace neutrino {
    namespace {
        [[nodiscard]] std::size_t checked_bit_count(int width, int height) {
            ENFORCE(width >= 0 && height >= 0, "bitmask dimensions must be non-negative");

            const auto w = static_cast <std::size_t>(width);
            const auto h = static_cast <std::size_t>(height);
            const auto max_int = static_cast <std::size_t>(std::numeric_limits <int>::max());
            ENFORCE(h == 0 || w <= max_int / h, "bitmask dimensions are too large");
            return w * h;
        }

        [[nodiscard]] std::size_t bit_index(int x, int y, int width) noexcept {
            return static_cast <std::size_t>(y) * static_cast <std::size_t>(width)
                + static_cast <std::size_t>(x);
        }

        // How an indexed format stores its pixels: bits per pixel, and whether a byte's first
        // pixel is in its high bits.
        struct index_layout {
            int bits;
            bool high_first;
        };

        // Empty for a format that is not indexed.
        [[nodiscard]] std::optional <index_layout> layout_of(pixel_format format) noexcept {
            switch (format) {
                case pixel_format::INDEX1LSB:
                    return index_layout{1, false};
                case pixel_format::INDEX1MSB:
                    return index_layout{1, true};
                case pixel_format::INDEX4LSB:
                    return index_layout{4, false};
                case pixel_format::INDEX4MSB:
                    return index_layout{4, true};
                case pixel_format::INDEX8:
                    return index_layout{8, true};
                default:
                    return std::nullopt;
            }
        }

        // The index of pixel @p x of @p row.
        [[nodiscard]] std::uint32_t index_at(std::span <const std::uint8_t> row, int x, index_layout layout) {
            const std::size_t bit = static_cast <std::size_t>(x) * static_cast <std::size_t>(layout.bits);
            const auto offset = static_cast <int>(bit % 8);
            const int shift = layout.high_first ? 8 - layout.bits - offset : offset;
            return (std::uint32_t{row[bit / 8]} >> shift) & ((1U << layout.bits) - 1U);
        }
    }

    // =========================================================================
    // bitmask Implementation
    // =========================================================================

    bitmask::bitmask(int width, int height)
        : m_width(width), m_height(height), m_bits(checked_bit_count(width, height), 0) {
    }

    void bitmask::set(int x, int y, bool val) {
        if (x >= 0 && x < m_width && y >= 0 && y < m_height) {
            m_bits[bit_index(x, y, m_width)] = val ? 1 : 0;
        }
    }

    bool bitmask::get(int x, int y) const noexcept {
        if (x < 0 || x >= m_width || y < 0 || y >= m_height) {
            return false;
        }
        return m_bits[bit_index(x, y, m_width)] != 0;
    }

    std::span <const std::uint8_t> bitmask::row(int y) const {
        ENFORCE(y >= 0 && y < m_height, "bitmask row", y, "is outside a mask of height", m_height);
        return {m_bits.data() + bit_index(0, y, m_width), static_cast <std::size_t>(m_width)};
    }

    bool bitmask::overlaps(const bitmask& other, int dx, int dy) const noexcept {
        int x1 = std::max(0, dx);
        int y1 = std::max(0, dy);
        int x2 = std::min(m_width, other.m_width + dx);
        int y2 = std::min(m_height, other.m_height + dy);

        if (x1 >= x2 || y1 >= y2) {
            return false;
        }

        const uint8_t* this_data = m_bits.data();
        const uint8_t* other_data = other.m_bits.data();

        for (int y = y1; y < y2; ++y) {
            const uint8_t* row_this = this_data + bit_index(x1, y, m_width);
            const uint8_t* row_other = other_data + bit_index(x1 - dx, y - dy, other.m_width);
            int count = x2 - x1;
            for (int i = 0; i < count; ++i) {
                if (row_this[i] && row_other[i]) {
                    return true;
                }
            }
        }
        return false;
    }


    bitmask make_bitmask(const image& img, rect area) {
        const auto width = static_cast <int>(img.width());
        const auto height = static_cast <int>(img.height());
        ENFORCE(area.w > 0 && area.h > 0, "make_bitmask: the area is empty:", area.w, "x", area.h);
        ENFORCE(area.x >= 0 && area.y >= 0 && std::int64_t{area.x} + area.w <= width
                && std::int64_t{area.y} + area.h <= height,
                "make_bitmask: the area at", area.x, area.y, "of", area.w, "x", area.h,
                "is not inside the image of", width, "x", height);
        bitmask mask(area.w, area.h);

        if (const auto layout = layout_of(img.format())) {
            // By index, the palette unread: the mask holds whatever colours the palette gives,
            // and two entries of one colour stay apart.
            const std::span <const std::uint8_t> bytes = img.pixels();
            ENFORCE(!bytes.empty(), "make_bitmask: the image's pixels can not be read");
            const std::optional <std::uint32_t> key = img.color_key();
            for (int y = 0; y < area.h; ++y) {
                const auto row = bytes.subspan(static_cast <std::size_t>(area.y + y) * img.pitch());
                for (int x = 0; x < area.w; ++x) {
                    mask.set(x, y, index_at(row, area.x + x, *layout) != key);
                }
            }
            return mask;
        }

        const int bits = sdlpp::bits_per_pixel(img.format());
        ENFORCE(bits <= 0 || bits >= 8, "make_bitmask: an image of", bits,
                "bits per pixel that is not INDEX1 or INDEX4 can not be read; convert it to INDEX8");
        // Converted to a format with alpha, a colour-keyed pixel has alpha 0 (build_atlas relies
        // on the same), so one test covers both sources of transparency.
        const auto rgba = img.convert(pixel_format::RGBA32);
        if (!rgba) {
            THROW_RUNTIME("make_bitmask: can not read the image's pixels:", rgba.error());
        }
        const std::span <const std::uint8_t> bytes = rgba->pixels();
        ENFORCE(!bytes.empty(), "make_bitmask: the image's pixels can not be read");
        for (int y = 0; y < area.h; ++y) {
            // RGBA32 is R, G, B, A in memory whatever the byte order: alpha is the fourth byte.
            const std::size_t row = static_cast <std::size_t>(area.y + y) * rgba->pitch();
            for (int x = 0; x < area.w; ++x) {
                mask.set(x, y, bytes[row + static_cast <std::size_t>(area.x + x) * 4 + 3] != 0);
            }
        }
        return mask;
    }
}
