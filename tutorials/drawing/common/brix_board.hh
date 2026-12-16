//
// Created by igor on 16/12/2026.
//

/**
 * @file brix_board.hh
 * @brief The brix-style board tutorials 15 and 16 turn in 3-D: 8×8 tiles of 12 pixels, gems
 *        on some of them, and a frame, drawn into a 96×96 target.
 *
 * Plain drawing with the painter's primitives: it lives here so that each tutorial shows only
 * what it teaches. Tutorial 15 draws it into a texture made with compose() and draws that
 * through a mesh; tutorial 16 draws it into a layer of its own, turned by its style.
 */

#pragma once

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/primitives.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace brix_board {
    inline constexpr int tiles = 8;               // across and down
    inline constexpr int tile = 12;               // a tile's side, in pixels
    inline constexpr int pixels = tiles * tile;   // the board's side, in pixels

    /// A number from 0 to 1 that looks random, the same for the same (x, y).
    [[nodiscard]] inline float hash01(int x, int y) {
        std::uint32_t h = static_cast <std::uint32_t>(x) * 374761393u + static_cast <std::uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13u)) * 1274126177u;
        h ^= h >> 16u;
        return static_cast <float>(h >> 8u) / 16777216.0f;
    }

    /// The board, into a target @ref pixels × @ref pixels: dark tiles in a checkerboard, a gem
    /// on most of them, and a frame.
    inline void draw() {
        using neutrino::color;
        constexpr std::array <color, 5> gems{
            color{231, 76, 60, 255}, color{241, 196, 15, 255}, color{46, 204, 113, 255},
            color{52, 152, 219, 255}, color{155, 89, 182, 255}};
        for (int row = 0; row < tiles; ++row) {
            for (int col = 0; col < tiles; ++col) {
                const neutrino::rect at{col * tile, row * tile, tile, tile};
                neutrino::draw_rect_fill(at, (col + row) % 2 == 0 ? color{28, 32, 46, 255} : color{40, 46, 64, 255});
                if (hash01(col, row + 50) < 0.6f) {
                    const float cx = static_cast <float>(at.x) + 6.0f;
                    const float cy = static_cast <float>(at.y) + 6.0f;
                    const std::array <neutrino::render_pos, 4> diamond{
                        neutrino::render_pos{cx, cy - 5.0f}, neutrino::render_pos{cx + 4.0f, cy},
                        neutrino::render_pos{cx, cy + 5.0f}, neutrino::render_pos{cx - 4.0f, cy}};
                    const auto which = static_cast <std::size_t>(hash01(col + 7, row) * static_cast <float>(gems.size()));
                    neutrino::fill_polygon(diamond, gems[std::min(which, gems.size() - 1)]);
                }
            }
        }
        neutrino::draw_rect(neutrino::rect{0, 0, pixels, pixels}, color{120, 126, 160, 255});
    }
}
