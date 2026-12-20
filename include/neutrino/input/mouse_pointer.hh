//
// Created by igor on 20/12/2026.
//

#pragma once

#include <neutrino/neutrino_export.h>
#include <neutrino/video/anchor.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/sprite/sprite.hh>

/**
 * @file
 * @brief The mouse pointer: shown or hidden, the system's arrow, a picture, an atlas picture or
 *        an animation.
 *
 * The pointer is the operating system's (render_model.md §5.7): drawn over the window with no
 * layer and no frame of lag, and not a scene's. Its pictures are in render pixels, as the
 * game's art is: the engine scales them to the window with nearest-neighbour filtering, by the
 * window coordinates one render pixel spans rounded to a whole number (at least 1), and makes
 * the pointer again when that changes (a resize, a fullscreen switch, a move to a display of
 * another density); an animation goes on from the frame it is on. The scaled pictures sit in
 * window coordinates; the window system may scale them again for a high-density display.
 *
 * The engine keeps a copy of the pictures it was given, so the image, the sprite or the atlas
 * can go once the call returns. An image's pixels are taken as they are: its colour and alpha
 * modulation (a CPU blit's) are not, as texture::from_image() does not take them.
 *
 * Each call needs a running application, from ready() until teardown() (ENFORCE), and the main
 * thread. A pointer the window system refuses, or whose pixels the renderer cannot read back
 * from an atlas, is logged, and the one shown before stays. A wrong argument is the game's
 * error and fails ENFORCE.
 */

namespace neutrino {
    /// @brief Show or hide the pointer over the window.
    NEUTRINO_EXPORT void set_mouse_pointer_visible(bool visible);

    /// @brief Is the pointer shown? Hiding it is the game's choice: true until it asks.
    [[nodiscard]] NEUTRINO_EXPORT bool is_mouse_pointer_visible();

    /// @brief Point with @p picture, its pixel at @p hotspot over the mouse position: anchor's
    ///        fractions of its size or its pixels, as quad_params::pivot. A hotspot outside the
    ///        picture moves to its nearest edge.
    ///        ENFORCE: @p picture holds pixels.
    NEUTRINO_EXPORT void set_mouse_pointer(const image& picture, anchor hotspot = anchor::top_left);

    /// @brief Point with @p picture, held by its pivot, as draw_picture() holds it. Its pixels
    ///        are read from the atlas when called: drawing it later changes nothing.
    ///        ENFORCE: @p picture is a picture of an uploaded atlas (get_picture_properties())
    ///        and holds pixels.
    NEUTRINO_EXPORT void set_mouse_pointer(atlas_address picture);

    /**
     * @brief Point with @p pointer's frames, its pivot as the hotspot.
     *
     * A still is a fixed pointer. An animated sprite plays as it is drawn: each frame for its
     * duration, again from the start when it loops, and on its last frame for good when played
     * once. The window system plays it on its own clock, which keeps running while the scenes
     * are paused, with the durations rounded to milliseconds (Windows rounds them again, to
     * sixtieths of a second); one that cannot animate pointers shows the first frame.
     *
     * The frames are read from their atlas when called: drawing them later changes nothing.
     *
     * ENFORCE: @p pointer is a sprite; its frames hold pixels, are of one size and have one
     * pivot (the window system holds a pointer by one hotspot).
     */
    NEUTRINO_EXPORT void set_mouse_pointer(sprite_id pointer);

    /// @brief Point with the system's arrow again, as before any set_mouse_pointer().
    NEUTRINO_EXPORT void reset_mouse_pointer();
}
