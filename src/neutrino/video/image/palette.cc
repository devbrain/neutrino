//
// Created by igor on 28/10/2026.
//

#include <neutrino/video/image/palette.hh>
#include <neutrino/video/image/palette_builder.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include <failsafe/enforce.hh>

namespace neutrino {
    namespace {
        // The VGA BIOS's mode 13h palette as 6-bit DAC triples (0..63).
        [[nodiscard]] constexpr std::array <std::uint8_t, 3 * 256> vga_dac() {
            std::array <std::uint8_t, 3 * 256> dac{};
            std::size_t at = 0;
            const auto put = [&](int r, int g, int b) {
                dac[at++] = static_cast <std::uint8_t>(r);
                dac[at++] = static_cast <std::uint8_t>(g);
                dac[at++] = static_cast <std::uint8_t>(b);
            };
            // The 16 EGA colours: 42 is two thirds of 63, 21 one third (brown is dark yellow
            // with its green halved).
            constexpr int ega[16][3] = {
                {0, 0, 0}, {0, 0, 42}, {0, 42, 0}, {0, 42, 42},
                {42, 0, 0}, {42, 0, 42}, {42, 21, 0}, {42, 42, 42},
                {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63},
                {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63}
            };
            for (const auto& c : ega) {
                put(c[0], c[1], c[2]);
            }
            constexpr int grays[16] = {0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63};
            for (const int v : grays) {
                put(v, v, v);
            }
            // Each run: a channel's low value, three steps, and its high value. A run goes
            // round the hues blue, magenta, red, yellow, green, cyan in 24 entries, one
            // channel rising or falling at a time.
            constexpr int runs[9][5] = {
                {0, 16, 31, 47, 63}, {31, 39, 47, 55, 63}, {45, 49, 54, 58, 63},
                {0, 7, 14, 21, 28}, {14, 17, 21, 24, 28}, {20, 22, 24, 26, 28},
                {0, 4, 8, 12, 16}, {8, 10, 12, 14, 16}, {11, 12, 13, 15, 16}
            };
            for (const auto& run : runs) {
                const int lo = run[0];
                const int hi = run[4];
                const int up[4] = {run[0], run[1], run[2], run[3]};
                const int down[4] = {run[4], run[3], run[2], run[1]};
                for (const int v : up) { put(v, lo, hi); }   // blue to magenta: red rises
                for (const int v : down) { put(hi, lo, v); } // magenta to red: blue falls
                for (const int v : up) { put(hi, v, lo); }   // red to yellow: green rises
                for (const int v : down) { put(v, hi, lo); } // yellow to green: red falls
                for (const int v : up) { put(lo, hi, v); }   // green to cyan: blue rises
                for (const int v : down) { put(lo, v, hi); } // cyan to blue: green falls
            }
            // The last 8 entries stay black.
            return dac;
        }

        constexpr std::array <std::uint8_t, 3 * 256> vga_table = vga_dac();

        [[nodiscard]] palette from_dac(std::size_t entries) {
            palette_builder b(static_cast <int>(entries));
            b.load(0, std::span <const std::uint8_t>(vga_table).first(3 * entries), palette_encoding::vga6);
            return std::move(b).build();
        }
    }

    palette load_palette(std::span <const std::uint8_t> bytes, palette_encoding enc) {
        ENFORCE(!bytes.empty(), "Can not create an empty palette");
        ENFORCE(bytes.size() % 3 == 0, "Number of bytes in the palette should be divisible by 3");
        const std::size_t n = bytes.size() / 3;
        ENFORCE(n <= 256, "Can not create a palette with more than 256 entries, got", n);
        palette_builder b(static_cast <int>(n));
        b.load(0, bytes, enc);
        return std::move(b).build();
    }

    color from_vga6(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        ENFORCE(r <= 63 && g <= 63 && b <= 63, "A VGA6 channel holds 0 to 63, not",
                static_cast <int>(std::max({r, g, b})));
        // The top bits repeated into the bottom, so 63 becomes 255.
        const auto expand = [](std::uint8_t v) { return static_cast <std::uint8_t>((v << 2) | (v >> 4)); };
        return color{expand(r), expand(g), expand(b), 255};
    }

    palette ega_palette() {
        return from_dac(16);
    }

    palette vga_palette() {
        return from_dac(256);
    }

    palette cga_palette(cga_set set, bool bright, std::uint8_t background) {
        ENFORCE(background < 16, "A CGA background is one of the 16 EGA colours, not", static_cast <int>(background));
        // The set's colours as EGA indices; the bright ones are 8 entries on.
        std::array <std::uint8_t, 3> colours{};
        switch (set) {
            case cga_set::green_red_brown:
                colours = {2, 4, 6};
                break;
            case cga_set::cyan_magenta_white:
                colours = {3, 5, 7};
                break;
            case cga_set::cyan_red_white:
                colours = {3, 4, 7};
                break;
        }
        ENFORCE(colours[0] != 0, "Not a CGA colour set:", static_cast <int>(set));
        const auto ega_entry = [](std::uint8_t index) {
            return std::span <const std::uint8_t>(vga_table).subspan(3u * index, 3);
        };
        palette_builder b(4);
        b.load(0, ega_entry(background), palette_encoding::vga6);
        for (std::size_t k = 0; k < colours.size(); ++k) {
            const auto index = static_cast <std::uint8_t>(colours[k] + (bright ? 8 : 0));
            b.load(static_cast <int>(k) + 1, ega_entry(index), palette_encoding::vga6);
        }
        return std::move(b).build();
    }
}
