//
// Created by igor on 10/12/2026.
//

#pragma once

#include <nuklearpp/nuklear.hh>

namespace neutrino::detail {
    class ui_state;

    /**
     * @brief Draws the frame Nuklear built for @p ui with the painter, into the target bound now
     *        (the UI's layer), in a painter state of its own (render_model.md R59).
     *
     * Each command is drawn as the painter draws its shapes, scaled by the UI scale:
     * - fills (rectangles, gradients, circles, pies, triangles, polygons) cover the area between
     *   their coordinates, which are edges: a rectangle {x, y, w, h} fills its w × h units;
     * - strokes (lines, curves, polylines, triangles, polygons) run through the units their
     *   coordinates name, as draw_line(point, point) runs through pixels; a rectangle's or a
     *   circle's border lies inside it, so a one-unit border is one unit of the cell;
     * - text is drawn with draw_text in the font a ui_font names, its scale times the UI's;
     * - images are an atlas picture's, a layer's texture or a draw_in target's, the region
     *   stretched onto the command's rectangle and tinted by its colour;
     * - a scissor is the painter's clip.
     *
     * ENFORCE: a text's font is a ui_font's (to_nk_font); an image is one of neutrino's
     * (to_nk_image, picture_part, nine_slice, draw_in).
     */
    void draw_frame(nk_context& ctx, const ui_state& ui);
}
