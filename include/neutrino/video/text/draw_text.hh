//
// Created by igor on 06/12/2026.
//

#pragma once

/**
 * @file draw_text.hh
 * @brief Drawing text (font_plan.md FM3): on the painter, one glyph quad per glyph, or into a
 *        CPU image; both from the layout of text_layout.hh.
 *
 * draw_text follows the contract of primitives.hh: render-space coordinates, the pixel_snap
 * policy, draw-failure counting, and the current scene's painter state (layer, target, clip,
 * blend). Each glyph is drawn as draw_picture() draws its picture, with
 * @c text_params::scale as the scale and @c text_params::color as the tint; positions are
 * whole pixels (T3).
 *
 * At a point, the point holds the text: y is the top of the first line's cell; x is the left
 * edge of the text for text_align::left, its centre for center, its right edge for right.
 * Lines are aligned within the widest one, so each centred line is centred on x. In a box,
 * the text is wrapped to the box's width (as by wrap()) and each line aligned within it;
 * lines past the box's bottom are drawn too (set a clip to cut them off).
 *
 * Both return the layout box: where the lines sit, from the leftmost line's start to the
 * rightmost line's end, and from the top to the last line's bottom -- measure()'s size,
 * placed. It does not depend on the shapes of the letters, and spaces at the end of a line
 * are not in it.
 */

#include <string_view>

#include <neutrino/geometry_types.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>

namespace neutrino {
    /**
     * @brief Draw @p text held by @p position (see the file comment).
     * @return The layout box.
     * @throws std::runtime_error for an unknown font, a scale that is not positive, or no
     *         current scene.
     */
    NEUTRINO_EXPORT rect draw_text(const point& position, std::string_view text, font_id font,
                                   const text_params& params = {});

    /**
     * @brief Draw @p text wrapped to @p box's width, from its top-left, each line aligned
     *        within the box.
     * @return The layout box.
     * @throws std::runtime_error for an unknown font, a scale that is not positive, or no
     *         current scene.
     */
    NEUTRINO_EXPORT rect draw_text(const rect& box, std::string_view text, font_id font,
                                   const text_params& params = {});

    /**
     * @brief Draw @p text into @p target, laid out and placed as draw_text(point) places it, in
     *        @p target's pixels (font_plan.md FM3 item 3).
     *
     * Each glyph's picture is copied from the font's pages in system memory (kept since
     * register_font), scaled by nearest neighbour, tinted by @c text_params::color and
     * alpha-blended over @p target -- the formula draw_text's quads are blended with, so on a
     * target cleared alike both give the same pixels. Pixels outside @p target are skipped.
     *
     * @throws std::runtime_error for an unknown font, a scale that is not positive, an empty
     *         target, or a blit that fails.
     */
    NEUTRINO_EXPORT void render_text(image& target, const point& position, std::string_view text, font_id font,
                                     const text_params& params = {});
}
