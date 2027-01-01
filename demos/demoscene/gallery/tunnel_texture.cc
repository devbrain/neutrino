#include "tunnel_texture.hh"

#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace demoscene::tunnel_texture {

namespace {

neutrino::color rgb(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    return {r, g, b};
}

} // namespace

std::vector <std::uint8_t> make(int pattern) {
    std::vector <std::uint8_t> texture(static_cast <std::size_t>(size * size), 0);
    switch (pattern) {
    case 0: { // Stone: light and dark squares of 16 pixels, grained by (13x + 17y) mod 25
        for (int y = 0; y < size; ++y) {
            const int ty = y / 16;
            for (int x = 0; x < size; ++x) {
                const int tx = x / 16;
                const bool check = ((tx ^ ty) & 1) == 0;
                const int grain = (x * 13 + y * 17) % 25;
                const int val = check ? (190 + grain) : (60 + grain);
                texture[static_cast <std::size_t>(y * size + x)] =
                    static_cast <std::uint8_t>(euler::clamp(val, 10, 250));
            }
        }
        break;
    }
    case 1: { // Hex: lines every 32 pixels across, down and on both diagonals
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                int val = 20;
                if (x % 32 < 2 || y % 32 < 2 || ((x + y) % 32 < 2) || ((x - y + 256) % 32 < 2)) {
                    val = 220;
                } else if ((x % 32 == 16) && (y % 32 == 16)) {
                    val = 180;
                }
                texture[static_cast <std::size_t>(y * size + x)] = static_cast <std::uint8_t>(val);
            }
        }
        break;
    }
    case 2: { // Organic: ribs of sin(0.15y) + 0.5·cos(0.18x)
        for (int y = 0; y < size; ++y) {
            const float fy = static_cast <float>(y);
            for (int x = 0; x < size; ++x) {
                const float fx = static_cast <float>(x);
                const float rib = euler::sin(fy * 0.15f) + 0.5f * euler::cos(fx * 0.18f);
                const int val = static_cast <int>(130.0f + rib * 90.0f);
                texture[static_cast <std::size_t>(y * size + x)] =
                    static_cast <std::uint8_t>(euler::clamp(val, 15, 245));
            }
        }
        break;
    }
    default:
        break;
    }
    return texture;
}

std::array <neutrino::color, 256> palette(int theme) {
    std::array <neutrino::color, 256> colors{};

    colors[0] = rgb(4, 4, 8); // the tunnel's far end, near black

    switch (theme) {
    case 0: { // dark brown through gold to white
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast <float>(i) / 255.0f;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                colors[static_cast <std::size_t>(i)] = rgb(static_cast <std::uint8_t>(60 + u * 185),
                                                           static_cast <std::uint8_t>(20 + u * 120),
                                                           static_cast <std::uint8_t>(u * 20));
            } else {
                const float u = (t - 0.6f) / 0.4f;
                colors[static_cast <std::size_t>(i)] = rgb(255,
                                                           static_cast <std::uint8_t>(140 + u * 115),
                                                           static_cast <std::uint8_t>(20 + u * 235));
            }
        }
        break;
    }
    case 1: { // navy through turquoise to white
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast <float>(i) / 255.0f;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                colors[static_cast <std::size_t>(i)] = rgb(static_cast <std::uint8_t>(u * 30),
                                                           static_cast <std::uint8_t>(40 + u * 170),
                                                           static_cast <std::uint8_t>(70 + u * 185));
            } else {
                const float u = (t - 0.6f) / 0.4f;
                colors[static_cast <std::size_t>(i)] = rgb(static_cast <std::uint8_t>(30 + u * 225),
                                                           static_cast <std::uint8_t>(210 + u * 45),
                                                           255);
            }
        }
        break;
    }
    case 2: { // dark green through green to pale yellow
        for (int i = 1; i <= 255; ++i) {
            const float t = static_cast <float>(i) / 255.0f;
            if (t < 0.6f) {
                const float u = t / 0.6f;
                colors[static_cast <std::size_t>(i)] = rgb(static_cast <std::uint8_t>(u * 40),
                                                           static_cast <std::uint8_t>(40 + u * 190),
                                                           static_cast <std::uint8_t>(10 + u * 40));
            } else {
                const float u = (t - 0.6f) / 0.4f;
                colors[static_cast <std::size_t>(i)] = rgb(static_cast <std::uint8_t>(40 + u * 215),
                                                           255,
                                                           static_cast <std::uint8_t>(50 + u * 190));
            }
        }
        break;
    }
    default:
        break;
    }
    return colors;
}

} // namespace demoscene::tunnel_texture
