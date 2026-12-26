//
// Created by igor on 20/11/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include <neutrino/video/painter/composition.hh>
#include <neutrino/video/texture/texture.hh>

#include "video/painter/painter_context.hh"
#include "video/painter/painter_state_stack.hh"

namespace neutrino {
    class base_scene;
}

namespace neutrino::detail {
    class scene_canvas;
    class layer_stack;
    class running_transition;

    /**
     * @brief Switches for the shortcuts that give the same pixels with less work. Both are on;
     *        the tests turn them off to check that the long way gives the same pixels.
     */
    struct render_shortcuts {
        /// The bottom full-screen scene draws straight into the target when its scene canvas would
        /// only copy it 1:1.
        bool bottom_scene_into_target{true};
        /// The base layer's texture serves as the scene canvas when drawing it onto a cleared scene canvas
        /// would copy it exactly.
        bool base_layer_as_scene_canvas{true};
    };

    /// @brief The switches; main thread only.
    [[nodiscard]] render_shortcuts& shortcuts() noexcept;

    /// @brief True if @p c is default_compositor, the one every scene starts with. A copy of it
    ///        made across a DLL boundary may not compare equal; it then counts as the scene's
    ///        own, which only costs the shortcuts.
    [[nodiscard]] bool is_default_compositor(const compositor& c) noexcept;

    /// @brief Where a scene's frame draws.
    enum class frame_target : std::uint8_t {
        /// Onto the scene canvas, or into its layers, combined onto the scene canvas. A scene canvas
        /// that cannot be made discards what is drawn.
        scene_canvas,
        /// As @c scene_canvas, but in a scene without layers whose scene canvas cannot be made, straight
        /// into the target bound now: the bottom scene, whose picture is the first in the
        /// target, so drawing there gives the picture its scene canvas would have.
        scene_canvas_or_bound_target,
        /// Straight into the target bound now: the bottom full-screen scene when its scene canvas
        /// would only copy it 1:1. Its every-frame scene canvas gives its texture back.
        bound_target,
    };

    /**
     * @brief One scene's frame: brackets its render(), then combines its layers.
     *
     * The scene manager makes one around each scene's render():
     * @code
     * detail::scene_frame frame(scene, below);
     * scene->render();
     * frame.finish();
     * @endcode
     * The constructor makes the scene's painter state current for the frame, then starts
     * the scene canvas's frame, with the geometry of the target bound now, which the scene
     * canvas and the layers mirror. In a scene without layers it binds
     * the scene canvas, so render() draws onto it. In a scene with layers it starts the layer frame
     * instead (layer_stack::begin_frame(), which pushes the base layer), and makes the scene's
     * layers the ones the free push_layer() / pop_layer() reach; the scene canvas is bound only when
     * the layers are combined.
     *
     * finish() ends the frame. Without layers it marks the scene canvas drawn. With layers it ends
     * the layer frame (layer_stack::end_frame(), which fails if a layer is left pushed), then
     * combines: binds the scene canvas, runs the scene's compositor with the default painter
     * state and a composition whose below() is @p below, and marks the layers pushed this
     * frame and the scene canvas drawn. When the base layer's texture can serve as the result —
     * the default compositor, the base layer's settings the identity, an every-frame scene canvas —
     * the declared layers are drawn straight onto it and the scene canvas shows it. A scene canvas that
     * cannot be made skips the compositor. Then it ends the scene canvas's frame and its binding,
     * and checks that the frame popped every push_state() it pushed, as the compositor must
     * too: a push left is popped, and the frame fails naming it. The destructor puts back the
     * painter state current before the frame.
     *
     * If render() throws, finish() is not reached and the destructor ends every push instead
     * (layer_stack::abort_frame()) and the scene canvas's binding, so the target bound before the
     * frame is bound again. If the compositor throws, its bindings and state end with it.
     * Either way the destructor ends the frame: no scene's layers are current afterwards.
     *
     * A transition given to the frame is drawn over the scene's picture at
     * the end of finish(), after render() and the compositor: onto the scene canvas, or into the
     * target where the scene draws straight there, with the default painter state. Then
     * the base layer's texture never serves as the scene canvas: the transition would draw on
     * the base layer. A scene canvas that cannot be made discards it, as it does the scene's drawing.
     *
     * A null scene makes a frame with nothing in it: nothing is bound or pushed, push_layer()
     * fails as in a scene without layers, and the painter state current before stays so.
     *
     * Frames do not nest: scenes render one after another. Main thread only.
     */
    class scene_frame {
        public:
            /// @brief Starts the frame of @p scene, or an empty frame if null. @p below: the
            ///        scene canvases of the scenes drawn under it, bottom to top, for its compositor;
            ///        they must outlive the frame. @p onto: where it draws. @p over: a
            ///        transition drawn over its picture, or null; it must outlive the frame.
            ///        ENFORCE: no other frame is open; a scene drawn onto the bound target has
            ///        no layers.
            explicit scene_frame(base_scene* scene, std::span <const texture* const> below = {},
                                 frame_target onto = frame_target::scene_canvas,
                                 const running_transition* over = nullptr);
            /// @brief Ends the frame: aborts it if finish() was not reached. Never throws.
            ~scene_frame();

            scene_frame(const scene_frame&) = delete;
            scene_frame& operator=(const scene_frame&) = delete;

            /// @brief render() returned: without layers, marks the scene canvas drawn; with layers,
            ///        ends the layer frame and combines. Then draws the transition, if given,
            ///        and ends the scene canvas's frame and binding. ENFORCE (from end_frame()): only
            ///        the base layer is left pushed; on that failure every push has already
            ///        been ended, so the destructor has nothing to undo; a push the transition
            ///        leaves is popped, then fails. What the compositor or the transition
            ///        throws passes through.
            void finish();

            /// @brief True when render() draws straight into the target bound before the frame:
            ///        the scene draws there (frame_target::bound_target), or its scene canvas could
            ///        not be made in a scene without layers drawn with
            ///        frame_target::scene_canvas_or_bound_target. A failed base layer discards.
            [[nodiscard]] bool draws_into_target() const;

            /// @brief True while a frame is open (painter_context::frame), whether or not its
            ///        scene has layers; the compositor runs inside it.
            [[nodiscard]] static bool rendering() noexcept;
            /// @brief The layers of the scene being rendered; null outside a frame, and in a
            ///        scene without layers.
            [[nodiscard]] static layer_stack* get_current_layers_stack() noexcept;
            /// @brief clear() and clear(c) for the scene being rendered: what its draws land on
            ///        now, to @p c, or else to that target's own clear colour. A texture the
            ///        game bound in render() (texture::bind()), to transparent; otherwise its
            ///        current layer, to the layer's clear colour; without layers, its scene canvas,
            ///        to transparent; drawing straight into the target, that target, to black;
            ///        a layer or a scene canvas that could not be made, nothing. ENFORCE: a frame is
            ///        open; with layers, a layer frame is (not while combining).
            static void clear_current(const std::optional <color>& c);
        private:
            /// The target the frame draws on now when the game has bound nothing: the current
            /// layer's texture; without layers, the scene canvas's; else the target bound before the
            /// frame. Null for a layer whose texture could not be made, and for the window.
            [[nodiscard]] const texture* own_target() const;
            /// Runs the compositor onto the scene canvas, then marks the pushed layers drawn.
            void combine();
            /// Draws m_over over the scene's picture, with the default painter state.
            void draw_over();

            /// The scene's painter state, current for the frame; none for a null scene. Made
            /// before anything is bound, so the scene canvas and the layers take its clip, and ended
            /// after the binding, so the target bound before gets back the clip it had.
            std::optional <painter_state_stack::current_scope> m_painter;
            layer_stack* m_layers;
            scene_canvas* m_scene_canvas;
            const compositor* m_compositor;
            std::span <const texture* const> m_below;
            /// The transition drawn over the scene's picture, or null.
            const running_transition* m_over;
            /// The scene canvas bound for render() in a scene without layers.
            std::optional <renderer_target_scope> m_scene_canvas_binding;
            /// Instead of the binding, when the scene canvas could not be made and the scene may not
            /// draw into the target bound before: drawing does nothing.
            std::optional <discard_scope> m_discard;
            /// The texture bound when the frame began (painter_context::bound): where a scene
            /// drawing straight into the target draws; null for the window.
            const texture* m_bound_before;
            bool m_finished{false};
    };
}
