//
// The playfield backdrop: the KE_BORD wall + KE_FILL score/fill sheets drawn as the static
// per-level picture (draw_backdrop, presentation) and the playfield geometry the domain reads
// (compute_playfield_geometry). Both work off the uploaded sheets -- no raw surfaces, no
// manual blits.
//

#pragma once

#include <cstddef>

#include <neutrino/neutrino.hh>
#include <ke/assets/sprites.hh>

namespace rs {
    // KE screen + playfield geometry (mirrored from ke_dump render_level).
    inline constexpr int ke_screen_w = 320;
    inline constexpr int ke_screen_h = 200;
    inline constexpr int ke_cell_w = 16;
    inline constexpr int ke_cell_h = 8;
    inline constexpr int ke_grid_x = 16;
    inline constexpr int ke_grid_y = 24;
    inline constexpr int ke_paddle_bottom_y = 190; // the paddle's bottom edge rides this row
    // KE_FILL fixed HUD blocks (blocks 6..46 are the per-level fill tiles).
    inline constexpr std::size_t ke_fill_score_left = 0; // left score dummy
    inline constexpr std::size_t ke_fill_score_mid = 1; // centre score dummy
    inline constexpr std::size_t ke_fill_score_right = 2; // right score dummy
    inline constexpr std::size_t ke_fill_bar = 5; // horizontal bar under the score row

    // KE_BORD wall pillars.
    inline constexpr std::size_t ke_bord_left = 0;
    inline constexpr std::size_t ke_bord_right = 1;

    // KE_FILL block 6 is the level-entry fill tile (the engine cycles 6..46; draw_backdrop
    // defaults to block 6).
    inline constexpr std::size_t ke_default_fill_block = 6;

    // KE_FILL blocks 6..46 are the per-level fill tiles; successive levels step through
    // them, so each level's background differs (the original engine cycles 6..46 over time,
    // the same on every level).
    inline constexpr std::size_t ke_fill_block_first = ke_default_fill_block; // 6
    inline constexpr std::size_t ke_fill_block_count = 41; // blocks 6..46

    // The KE_FILL block for a level, cycling through 6..46 (level 0 -> ke_default_fill_block).
    // draw_backdrop requires the block (frame_rect): a KE_FILL sheet without it aborts,
    // naming the block.
    [[nodiscard]] inline std::size_t ke_fill_block_for_level(int level) {
        const auto l = static_cast <std::size_t>(level < 0 ? 0 : level);
        return ke_fill_block_first + (l % ke_fill_block_count);
    }

    // The playfield extent + paddle start, derived from the backdrop layout. The domain reads
    // this (bounds for physics, the paddle's start); it carries no pixels.
    struct playfield_geometry {
        int left_margin;
        int right_margin;
        int top_margin;
        int bottom_margin;
        neutrino::point paddle_start;
    };

    // The playfield geometry for the current level: margins from the KE_BORD pillars / KE_FILL
    // bar (read as frame rects off @p board / @p fill), and the paddle start centred to the
    // active paddle form (@p paddle). Level-invariant (the per-level fill tile does not move
    // the walls).
    [[nodiscard]] playfield_geometry compute_playfield_geometry(const ke_sheet& board,
                                                                const ke_sheet& fill,
                                                                const ke_sheet& paddle);

    // Draw the per-level backdrop as ke_dump does (render_level) onto the current target, a
    // ke_screen_w x ke_screen_h one in its own pixels (the scene's backdrop layer): a teal base,
    // the score dummies, a tiled KE_FILL block from y=16, the two KE_BORD wall pillars, and the
    // bar under the score, drawn in that order. It covers the whole target. @p fill_block selects the KE_FILL tile
    // (block 6 default).
    void draw_backdrop(const ke_sheet& board, const ke_sheet& fill,
                       std::size_t fill_block = ke_default_fill_block);
}
