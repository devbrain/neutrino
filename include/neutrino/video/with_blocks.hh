//
// Created by igor on 26/12/2026.
//

#pragma once

/**
 * @file with_blocks.hh
 * @brief The blocks that bind a target or lock pixels, WITH_TARGET and WITH_PIXELS: a scope
 *        that lasts as long as the block written after it. (WITH_STATE, WITH_LAYER and WITH_UI
 *        are beside the painter state, the layers and the UI they scope.)
 *
 * Each WITH_ block is a statement that runs the block after it: the block is the else branch of an if
 * whose condition is false, so the scope ends when the block does, also by return, break,
 * continue or an exception; an else written after the block belongs to the caller's own if,
 * and return, break and continue act on the caller's function and loop. Do not put a
 * semicolon after the parentheses: the scope would end at once, before the block (GCC's
 * -Wempty-body warns; Clang does not).
 */

#include <neutrino/detail/unique_name.hh>

/**
 * @brief Runs the block that follows with @p target taking the painter's calls, and binds the
 *        previous target again when the block ends: the bind() of @p target as a block.
 *        @p target is a target texture (texture::bind()), drawn into by the GPU, or a canvas
 *        (canvas::bind()), whose pixels the painter's shapes, lines and fills draw on, on the
 *        CPU. `WITH_TARGET(target)` keeps the contents; `WITH_TARGET(target, colour)` clears
 *        them to @p colour first.
 *
 * @code
 * WITH_TARGET(m_board, colors::black) {
 *     draw_rect_fill(rect{0, 0, 8, 8}, colors::red);
 * }
 * @endcode
 *
 * ENFORCE: as the bind() of @p target.
 */
#define WITH_TARGET(target, ...) \
    if (auto NEUTRINO_UNIQUE_NAME(neutrino_target_scope_) = (target).bind(__VA_ARGS__); false) { \
    } else

/**
 * @brief Runs the block that follows with the pixels of @p target locked as @p px:
 *        `lock()` as a block. @p target is a canvas (canvas_lock) or a streaming texture
 *        (pixel_lock, uploaded when the block ends).
 *
 * @code
 * WITH_PIXELS(m_canvas, px) {
 *     for (int y = 0; y < px.height(); ++y) {
 *         for (auto& entry : px.row(y)) {
 *             entry = 7;
 *         }
 *     }
 * }
 * @endcode
 *
 * ENFORCE: as the lock() of @p target.
 */
#define WITH_PIXELS(target, px) \
    if (auto px = (target).lock(); false) { \
    } else
