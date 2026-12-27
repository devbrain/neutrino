//
// Created by igor on 20/11/2026.
//

/// @file layer_ops.hh
/// @brief The layers of the scene being rendered: pushing, popping, clearing.

#pragma once

#include <neutrino/neutrino_export.h>
#include <neutrino/detail/unique_name.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/layer_id.hh>

namespace neutrino {
    /**
     * @brief Makes @p lid the current layer of the scene being rendered: what is drawn next
     *        goes onto it.
     *
     * Works only during a scene's render(), and reaches that scene's layers, so a helper can
     * push a layer without holding the scene. The first push of a layer in a frame clears it
     * unless it is redrawn on demand; pushing it again continues drawing on it. Pushes nest,
     * and every push is ended by a pop_layer() before render() returns. The painter state is
     * not touched: a layer is where draws go, the state how.
     *
     * ENFORCE: a scene is being rendered; it declared layers (base_scene::declare_layer); and
     * @p lid is one of them — a layer of another scene, or layer_id{}, is refused.
     */
    NEUTRINO_EXPORT void push_layer(layer_id lid);

    /**
     * @brief Ends the most recent push_layer(): the layer below it is current again, or the
     *        scene's base layer. The painter state is not touched.
     *
     * ENFORCE: a scene with layers is being rendered; something was pushed — the frame's own
     * push of the base layer does not count; and the bound target is still the layer's, so a
     * texture::bind() scope that outlived the layer fails here.
     */
    NEUTRINO_EXPORT void pop_layer();

    class layer_scope;

    /// @brief push_layer(@p lid) now; pop_layer() when the returned scope ends, also on an
    ///        exception. ENFORCE: as push_layer().
    [[nodiscard]] NEUTRINO_EXPORT layer_scope scoped_layer(layer_id lid);

    /**
     * @brief Ends a scoped_layer() push when it is destroyed.
     *
     * Movable, not assignable: scopes end in the reverse order of their creation, as pushes
     * and pops do, and assigning a newer scope over an older one would pop the newer push.
     * Ending one never throws: a failure is logged.
     */
    class NEUTRINO_EXPORT layer_scope {
        friend layer_scope scoped_layer(layer_id lid);

        public:
            /// @brief Takes @p other's push; @p other ends nothing.
            layer_scope(layer_scope&& other) noexcept;
            layer_scope& operator=(layer_scope&&) = delete;
            layer_scope(const layer_scope&) = delete;
            layer_scope& operator=(const layer_scope&) = delete;
            /// @brief Pops the push this scope owns, if it still owns one.
            ~layer_scope();
        private:
            /// push_layer(@p lid), owned by the new scope.
            explicit layer_scope(layer_id lid);
            /// True while the scope owns a push it has not ended.
            bool m_valid{false};
    };

    /**
     * @brief Clears what the scene being rendered draws on now, every pixel, to that target's
     *        clear colour: a texture bound in render() (texture::bind(), WITH_TARGET,
     *        compose()) to transparent; otherwise the current layer (the newest push, or the
     *        base layer) to the layer's — transparent, or opaque white for a @c mod layer — or,
     *        in a scene without layers, the scene's picture.
     *
     * Inside WITH_TARGET(canvas), in a scene's render() or not, it clears the canvas: an RGBA
     * one to transparent, an indexed one to entry 0.
     *
     * For an on-demand layer, the way to start again; an every-frame layer is cleared at its
     * first push anyway. A layer or a scene canvas whose texture could not be made has nothing to
     * clear. Outside a scene's render(), where draws land too, it clears the target bound
     * now, to transparent. ENFORCE: a scene is current, as for any painter call; a simplex
     * program clears its screen with the application's clear().
     */
    NEUTRINO_EXPORT void clear();

    /**
     * @brief Clears what the scene being rendered draws on now — the target clear() clears —
     *        to @p c: every pixel takes @p c, its alpha too.
     *
     * Just a clear: no blending, no tint, no clip, and no layer effect, so a @c mod layer
     * holds @p c too. A target texture holds it premultiplied, as it holds any colour; an
     * indexed canvas the entry nearest it.
     * ENFORCE: a scene is current, as for any painter call; a simplex program clears its
     * screen with the application's clear().
     */
    NEUTRINO_EXPORT void clear(const color& c);

    /**
     * @brief For an on-demand layer of the scene being rendered: true when it must be drawn in
     *        full — never drawn yet, or its contents lost to a resize, a change of logical
     *        presentation or a device reset — until the end of a frame that pushes it.
     *
     * One answer for the whole frame. Always false for an every-frame layer, which keeps
     * nothing. ENFORCE: a scene with layers is being rendered, and @p lid is one of them.
     */
    [[nodiscard]] NEUTRINO_EXPORT bool needs_redraw(layer_id lid);
}

/**
 * @brief Runs the block that follows with layer @p lid pushed: scoped_layer() as a block.
 *
 * @code
 * WITH_LAYER(m_hud) {
 *     draw_rect_fill(rect{0, 0, 320, 16}, colors::black);
 * }
 * @endcode
 *
 * The layer is popped when the block ends, also by return, break, continue or an exception.
 * A statement that runs the block after it: the block is the else branch of an if whose
 * condition is false, so an else written after the block belongs to the caller's own if,
 * and return, break and continue act on the caller's function and loop. Do not put a
 * semicolon after the parentheses: the scope would end at once, before the block (GCC's
 * -Wempty-body warns; Clang does not).
 * ENFORCE: as push_layer().
 */
#define WITH_LAYER(lid) \
    if (auto NEUTRINO_UNIQUE_NAME(neutrino_layer_scope_) = ::neutrino::scoped_layer(lid); false) { \
    } else
