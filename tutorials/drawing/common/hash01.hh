//
// Created by igor on 17/12/2026.
//

/**
 * @file hash01.hh
 * @brief hash01(): a number from 0 to 1 that looks random, the same for the same (x, y).
 *
 * The tutorials that scatter things over a grid pick with it: tutorial 14's terrain and
 * grass, tutorial 15's grass, and the gems of the brix board (brix_board.hh). The same
 * (x, y) gives the same number on every run, so a picture comes out the same each time.
 */

#pragma once

#include <cstdint>

namespace tutorials {
    /// A number from 0 to 1 that looks random, the same for the same (x, y).
    [[nodiscard]] inline float hash01(int x, int y) {
        std::uint32_t h = static_cast <std::uint32_t>(x) * 374761393u + static_cast <std::uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13u)) * 1274126177u;
        h ^= h >> 16u;
        return static_cast <float>(h >> 8u) / 16777216.0f;
    }
}
