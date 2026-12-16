//
// Created by igor on 16/12/2026.
//

#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/transition.hh>

#include "video/painter/composite_draw.hh"
#include "video/texture/texture_handle.hh"

namespace neutrino::detail {
    /**
     * @brief A transition's old picture (painter.md §2.19), on the window's pixel grid.
     *
     * It holds the window pixels whose centres are in the render area, as @c taken maps it:
     * copied from the window and drawn back in whole pixels, so it lands where it was on
     * every renderer, also under a render area that starts inside a pixel (an overscan, an
     * integer scale larger than the window). Where the render area reaches past the window,
     * the picture covers it all but holds nothing there: only @c shown is drawn.
     */
    struct old_picture {
        /// From the pool; given back with the picture.
        texture_handle texture;
        /// How the window mapped render space when the picture was taken.
        pixel_mapping taken;
        /// The window pixel at the picture's top-left: off the window where the render area
        /// is larger than it.
        point origin;
        /// The picture's pixels the window showed, the only ones drawn: all of it unless the
        /// render area reaches past the window.
        rect shown;
    };

    /**
     * @brief Makes the old picture from @p shot, a texture like the window that holds what the
     *        window shows, mapped by @p window: the pixels whose centres are in the render
     *        area, 1:1, over black, so opaque, with no colour or alpha modulation of its own (a
     *        pooled texture keeps its last owner's), and the part of it the window showed. Its
     *        texture is failed if one could not be made (logged).
     */
    [[nodiscard]] old_picture picture_of(texture& shot, const pixel_mapping& window);

    /**
     * @brief Fills the pixels whose centres are in @p r, in render units of the bound target,
     *        with @p c: in whole pixels, as transition_frame::draw_old() draws, so a fill of
     *        the area covers the pixels the old picture drawn whole covers. With the painter
     *        state's blend and clip. A painter call: ENFORCE a scene is current.
     */
    void fill_whole_pixels(const render_rect& r, const color& c);

    /**
     * @brief A transition while it runs (painter.md §2.19): the transition, its old picture
     *        and the scene it holds.
     *
     * The scene manager makes one at a change given a transition, and drops it when the
     * transition ends: the old picture goes back to the pool with it. Move-only.
     */
    class running_transition {
        public:
            /// @brief @p t over @p scene, with @p picture, whose texture is live.
            running_transition(transition t, old_picture picture, base_scene* scene) noexcept;

            /// @brief The scene held while it runs: the new scene of the change.
            [[nodiscard]] base_scene* scene() const noexcept;
            /// @brief The transition's update(); what it throws passes through.
            void update(sim_duration dt);
            /// @brief The transition's finished(); what it throws passes through.
            [[nodiscard]] bool finished() const;
            /// @brief True once a reset lost the old picture: a targets reset cleared it, or a
            ///        device reset could not make it again. It cannot be taken again: the
            ///        scenes it showed may be gone.
            [[nodiscard]] bool lost() const;
            /**
             * @brief The transition's draw(), into the target bound now, which shows the
             *        scene's picture: its canvas, or the target it draws straight into (R44).
             *        The old picture covers the render area of that target. The painter state
             *        is the caller's to set; what draw() throws passes through. ENFORCE: not
             *        lost().
             */
            void draw() const;
        private:
            transition m_transition;
            old_picture m_picture;
            base_scene* m_scene;
    };
}
