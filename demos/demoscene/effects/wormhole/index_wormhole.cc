#include "wormholes.hh"
#include "../../geometry/sine_table.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A tunnel drawn through a lookup map: each pixel holds which cell of a small tile it
 *        shows, and scrolling the tile moves the pattern along and round the tunnel.
 *
 * The map is made once, from rings d = 1 to 2399: ellipses of half-axes 320·d/2400 and
 * 240·d/2400 about column 160 and row 70 - 11·ln(d/1200), so the small rings sit low, at the
 * tunnel's far end. Each is walked at 2400 spokes, and the pixel spoke s reaches gets the cell
 * (s/8 mod 15, d/7 mod 15) of the 15x15 tile, the last ring to reach it winning: the tile repeats
 * 20 times round a ring and once every 105 rings out. A frame scrolls the tile by -c across and c
 * down, c growing 100 a second, and each pixel takes the scrolled tile's cell its map entry names.
 * The tile is five nested squares: 4 the outer one down to 1, and 0 the middle.
 *
 * Port notes: wormhole by Johan Gardhage (retro-demoeffects). The program loads its tile from a
 * picture; here the same 15x15 indices and 4 colours are made in code. Its first ring has no
 * size: the logarithm of 0 put it off the screen, so it drew nothing; here the rings start at the
 * second. Its scroll goes through unsigned ints, the left-going one as the two's complement of
 * its truncated count.
 */
class index_wormhole final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    index_wormhole();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "map = (s/8 mod 15) + 15·(d/7 mod 15) at (r·cos θ, r·sin θ - 11·ln(d/1200))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "wormhole.cpp: a 15x15 tile scrolled through a ring map made once, flowing into a tunnel and round it.";
    }

private:
    static constexpr int spokes = 2400;
    static constexpr int divs = 2400;
    static constexpr int tile = 15;

    void frame() override;

    std::array <std::uint8_t, tile * tile> m_tile{};
    std::vector <std::uint8_t> m_map = std::vector <std::uint8_t>(width * height);
    double m_frame_counter = 0;
};

index_wormhole::index_wormhole()
    : screen_effect(window_320x240, frame_start::clear) {
    for (int y = 0; y < tile; ++y) {
        for (int x = 0; x < tile; ++x) {
            const int edge = std::min({x, y, tile - 1 - x, tile - 1 - y});
            m_tile[static_cast <std::size_t>(y * tile + x)] = static_cast <std::uint8_t>(std::max(4 - edge, 0));
        }
    }
    screen().set_palette_color(1, neutrino::color(14, 23, 41));
    screen().set_palette_color(2, neutrino::color(37, 63, 111));
    screen().set_palette_color(3, neutrino::color(63, 108, 189));
    screen().set_palette_color(4, neutrino::color(75, 128, 225));

    std::vector <float> cos_table(spokes);
    std::vector <float> sin_table(spokes);
    fill_sine_table(cos_table, {.shape = wave::cosine});
    fill_sine_table(sin_table, {});
    for (int d = 1; d < divs; ++d) {
        const auto xd = static_cast <float>(width * d / divs);
        const auto yd = static_cast <float>(height * d / divs);
        const auto zd = static_cast <float>(-10 + std::log(2.0 * d / divs) * 11);
        for (int s = 0; s < spokes; ++s) {
            const float cos_s = cos_table[static_cast <std::size_t>(s)];
            const float sin_s = sin_table[static_cast <std::size_t>(s)];
            const auto x = static_cast <int>(xd * cos_s + static_cast <float>(width / 2));
            const auto y = static_cast <int>(yd * sin_s + static_cast <float>(height / 2) -
                                             static_cast <float>(height / 4) - zd);
            if (x >= 0 && x < width && y >= 0 && y < height) {
                m_map[static_cast <std::size_t>(y * width + x)] =
                    static_cast <std::uint8_t>((s / 8) % tile + tile * ((d / 7) % tile));
            }
        }
    }
}

void index_wormhole::frame() {
    const double deltatime = seconds_since_last_frame(time());
    m_frame_counter += deltatime * 100;
    // WORM_XDIR is -1 and WORM_YDIR 1
    const unsigned xframe = x86_unsigned(m_frame_counter * -1);
    const unsigned yframe = x86_unsigned(m_frame_counter);
    std::array <std::uint8_t, tile * tile> scrolled{};
    for (unsigned y = 0; y < tile; ++y) {
        for (unsigned x = 0; x < tile; ++x) {
            scrolled[tile * y + x] = m_tile[tile * ((y + yframe) % tile) + (x + xframe) % tile];
        }
    }
    gather(screen().pixels(), m_map, scrolled);
}

} // namespace

std::unique_ptr <effect_base> make_index_wormhole() {
    return std::make_unique <index_wormhole>();
}

} // namespace demoscene
