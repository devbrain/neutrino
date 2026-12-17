//
// Created by igor on 17/12/2026.
//

#pragma once

/**
 * @file image_slicer.hh
 * @brief Cutting a sheet image into the pictures of an @ref image_bank (sprite_layer_plan.md S5).
 *
 * For sprite sheets and tile sets drawn as one image: the bank is what build_atlas() takes, as
 * a decoder of a multi-picture file gives.
 *
 * @code{.cpp}
 * image sheet = load_image(assets::hero_png);
 * atlas hero = atlas::create(build_atlas(slice_grid(sheet, {.cell = {16, 24}}, anchor::bottom_centre)));
 * @endcode
 *
 * Every picture is a copy of its area in the sheet's own pixel format, with its palette and
 * colour key: an indexed sheet gives an indexed bank. In a sheet with an alpha channel and a
 * colour key, the keyed pixels come out with alpha 0, as build_atlas() and drawing treat them
 * anyway; elsewhere every pixel is copied as it is. A sheet of under 8 bits per pixel
 * (INDEX1, INDEX4) cannot be sliced; convert it first. Picture @c i has id @c i, and every
 * picture the one @p pivot given; a game whose pictures need different pivots sets
 * @c bank.entries[i].pivot before building the atlas.
 */

#include <cstddef>
#include <optional>
#include <span>

#include <neutrino/neutrino_export.h>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/anchor.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_bank.hh>

namespace neutrino {
    /**
     * @brief How slice_grid() cuts a sheet: cells of one size, row by row, as Tiled lays out a
     *        tileset's image.
     */
    struct grid_params {
        dim cell{};                         ///< the size of every cell; both sides positive
        int margin{0};                      ///< pixels before the first row and column
        int spacing{0};                     ///< pixels between two cells, across and down
        std::optional <std::size_t> count{}; ///< how many cells, row by row; unset: every whole cell
    };

    /**
     * @brief The pictures of @p sheet in @p areas, in order.
     *
     * @param sheet The image to cut; not changed.
     * @param areas Where each picture is in @p sheet: each with both sides positive, inside it.
     *        Areas may overlap.
     * @param pivot Every picture's pivot (image_bank::entry::pivot).
     * @throws std::runtime_error when @p sheet has under 8 bits per pixel (even with no
     *         areas), an area is empty or not inside @p sheet, or a picture cannot be made.
     */
    [[nodiscard]] NEUTRINO_EXPORT image_bank slice_image(const image& sheet, std::span <const rect> areas,
                                                         anchor pivot = anchor::top_left);

    /**
     * @brief The cells of @p sheet, row by row.
     *
     * The first cell's top-left is at (@c margin, @c margin); the next one across is
     * @c cell.width + @c spacing to the right, the next row @c cell.height + @c spacing down.
     * A row holds every cell that lies whole in the sheet, and so does a column: as in Tiled,
     * the margin is not needed at the right and bottom edges.
     *
     * @throws std::runtime_error when the cell is empty, the margin or the spacing is negative,
     *         @c count is unset and @p sheet holds no whole cell, @c count asks for more cells
     *         than it holds, or the sheet has under 8 bits per pixel (even with @c count 0).
     *         A @c count of 0 gives an empty bank.
     */
    [[nodiscard]] NEUTRINO_EXPORT image_bank slice_grid(const image& sheet, const grid_params& grid,
                                                        anchor pivot = anchor::top_left);
}
