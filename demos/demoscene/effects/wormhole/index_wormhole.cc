#include "wormholes.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief wormhole by Johan Gardhage (retro-demoeffects): a map of 320x240 indices into a 15x15
 *        tile, made once from 2400 rings of 2400 spokes, each ring further down and wider than
 *        the one before as the logarithm of its size; each frame the tile scrolls one way across
 *        and the other down, and the map turns it into a tunnel flowing towards the viewer.
 *
 * The program loads its tile, five nested squares in a blue ramp, from a picture; here the tile
 * is made in code, the same 15x15 indices and the same 4 colours. Its first ring has no size:
 * the logarithm of 0 puts it at an infinite height, which its x86 build makes an integer off the
 * screen, so it draws nothing; here it is left out. Its scroll goes through unsigned ints, the
 * left-going one as the two's complement of its truncated count.
 */
class index_wormhole final : public screen_effect {
    static constexpr int width = retro_320x240.size.width;
    static constexpr int height = retro_320x240.size.height;

public:
    index_wormhole();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "map = (s/8 mod 15) + 15·(d/7 mod 15) at (r·cos θ, r·sin θ - 11·ln(d/1200))";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "wormhole.cpp: a 15x15 tile scrolled through a ring map made once, flowing out of a tunnel.";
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
    : screen_effect(retro_320x240, frame_start::clear) {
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
    for (int i = 0; i < spokes; ++i) {
        cos_table[static_cast <std::size_t>(i)] = static_cast <float>(std::cos(2 * std::numbers::pi * i / spokes));
        sin_table[static_cast <std::size_t>(i)] = static_cast <float>(std::sin(2 * std::numbers::pi * i / spokes));
    }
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
    const double deltatime = retro_deltatime(time());
    m_frame_counter += deltatime * 100;
    // WORM_XDIR is -1 and WORM_YDIR 1
    const auto xframe = static_cast <unsigned>(static_cast <long long>(m_frame_counter * -1));
    const auto yframe = static_cast <unsigned>(static_cast <long long>(m_frame_counter));
    std::array <std::uint8_t, tile * tile> scrolled{};
    for (unsigned y = 0; y < tile; ++y) {
        for (unsigned x = 0; x < tile; ++x) {
            scrolled[tile * y + x] = m_tile[tile * ((y + yframe) % tile) + (x + xframe) % tile];
        }
    }
    const auto pixels = screen().pixels();
    for (std::size_t i = 0; i < m_map.size(); ++i) {
        pixels[i] = scrolled[m_map[i]];
    }
}

} // namespace

std::unique_ptr <effect_base> make_index_wormhole() {
    return std::make_unique <index_wormhole>();
}

} // namespace demoscene
