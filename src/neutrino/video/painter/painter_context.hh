//
// Created by igor on 23/11/2026.
//

#pragma once

#include <optional>
#include <utility>

#include <neutrino/geometry_types.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/texture/texture.hh>

namespace neutrino::detail {
    class canvas_binding;
    class painter_state_stack;
    class scene_frame;

    /**
     * @brief What is current for drawing: one per application.
     *
     * Three axes, each changed by scopes of its own, because they change at different times:
     *   - the scene the scene manager is calling into, whose painter state the draw calls read:
     *     painter_state_stack::current_scope;
     *   - the frame open now, one scene's render() and its compositor: scene_frame;
     *   - the bound target, which may discard what is drawn into it and which holds
     *     the painter's clip: discard_scope, texture::bind() and the
     *     renderer_target_scope it returns; or a canvas, canvas::bind() and the
     *     canvas_target_scope it returns, which the painter draws into on the CPU.
     * A layer push changes the target but not the state, so no scope sets more than one
     * axis.
     *
     * application_scoped: made at first use, destroyed when the application quits, so
     * each application starts with nothing current. Main thread only, like drawing.
     */
    struct painter_context {
        /// The current scene's painter state; null when no scene is current.
        painter_state_stack* scene{nullptr};
        /// The frame open now; null outside one.
        scene_frame* frame{nullptr};
        /// Drawing into the bound target does nothing: it is a layer's or a scene canvas's whose
        /// texture could not be made.
        bool discards{false};
        /// The texture bound now by texture::bind() — the engine's binds of layers and
        /// scene canvases go through it too; null while the target bound is one set otherwise (the
        /// window). clear() compares it with the frame's own target.
        const texture* bound{nullptr};
        /// The canvas bound now by canvas::bind(), which the painter's calls draw into in place
        /// of the GPU target; null while that target is bound. The GPU target is left as it was.
        const canvas_binding* canvas{nullptr};
        /// A function given to ui_frame::draw_in() is running: it draws into a cell's target,
        /// so the scene's layers are out of its reach (push_layer, pop_layer, needs_redraw and
        /// clear() fail).
        bool layers_closed{false};
        /// Why a painter call with no scene current fails, in place of the usual reason; null
        /// for the usual one. A simplex program's callbacks run with no scene current and this
        /// set, as such a program draws on its own screen (no_scene_reason_scope).
        const char* no_scene_reason{nullptr};

        /// The application's, made now if there is none. ENFORCE: the application is
        /// running (between on_ready() and on_quit()).
        [[nodiscard]] static painter_context& instance();
        /// The application's; null before its first use, and once the application quits.
        [[nodiscard]] static painter_context* maybe() noexcept;
    };

    /**
     * @brief At a frame boundary, @p when ("before a frame", "after a frame"): no frame is
     *        open and the bound target does not discard. What is left — a texture::bind()
     *        scope that ended out of order, after the failed layer or scene canvas it began in — is
     *        reset, logged (rate-limited) and counted in draw_failure_count(), and the frame
     *        draws as usual.
     *
     * The scene is not checked: one may be current around a frame — screenshot() from an
     * update, the test harness's — and only the engine's scopes set it. Never throws.
     */
    void check_idle(const char* when) noexcept;

    /**
     * @brief While alive, a painter call with no scene current fails saying @p reason, which
     *        must outlive the scope. Ending it puts back the reason from before.
     *
     * A scene made current inside the scope (an engine render, a texture restorer) draws as
     * usual: the reason only replaces the failure of a call with none current.
     */
    class no_scene_reason_scope {
        public:
            explicit no_scene_reason_scope(const char* reason);
            ~no_scene_reason_scope();
            no_scene_reason_scope(const no_scene_reason_scope&) = delete;
            no_scene_reason_scope& operator=(const no_scene_reason_scope&) = delete;
        private:
            /// The reason before this scope set it.
            const char* m_previous;
    };

    // ---- the bound target -----------------------------------------------------------------------

    /// True while the bound target discards drawing; false with no application.
    [[nodiscard]] bool target_discards() noexcept;

    // The painter's clip follows the painter: SDL keeps a clip per target, so it is put
    // on each target bound. A clip set straight on the renderer — a UI backend's — is kept
    // when the painter has none: only a texture just bound loses the clip it held. The
    // painter's clip is the current scene's; with no scene current there is none.

    /// Sets @p clip on the target bound now. A failure is logged and counted, like a draw's.
    void apply_clip(const std::optional <rect>& clip);

    /// apply_clip(), if there is a renderer. Never throws: a failure is counted.
    void try_apply_clip(const std::optional <rect>& clip) noexcept;

    /// The state of texture @p t just bound (texture::bind(), so layer pushes too): it is the
    /// bound texture, drawn into, inside a failed layer too, and in place of a bound canvas,
    /// and it gets the painter's clip if it has one; otherwise none, so a pooled texture does
    /// not keep its last owner's.
    void texture_bound(const texture& t);

    /// The canvas of @p c bound (canvas::bind()): the painter's calls draw into it, inside a
    /// failed layer too. The GPU target and its clip stay as they are.
    void canvas_bound(const canvas_binding& c);

    /// The canvas bound now; null while a GPU target is.
    [[nodiscard]] const canvas_binding* bound_canvas() noexcept;

    /// Every pixel of the bound canvas @p c takes @p colour, as clear() fills: no blending or
    /// clip; an indexed canvas the nearest entry. With no colour, an RGBA canvas is transparent
    /// and an indexed one entry 0, as a bound texture is cleared to transparent. A failure is
    /// logged and counted, like a draw's.
    void clear_bound_canvas(const canvas_binding& c, const std::optional <color>& colour);

    /// Every pixel of the target bound now takes @p c, its alpha too, as SDL clears: no
    /// blending, clip or viewport. A premultiplied texture holds @p c premultiplied; the
    /// window, or a target bound otherwise, holds @p c as it is. A failure is logged and
    /// counted, like a draw's.
    void clear_bound_target(const color& c);
    /// What a renderer_target_scope or a canvas_target_scope saves of the target bound when it
    /// begins.
    [[nodiscard]] target_state save_target() noexcept;

    /// Puts back what save_target() saved, when the target bound before is bound again:
    /// which texture or canvas it is, whether it discards, and its clip — the painter's if it
    /// has one; none if it had one when the scope began, since the target held that clip and it
    /// is gone; otherwise the target keeps its own. Never throws: a failure is counted.
    void restore_target(const target_state& saved) noexcept;

    /**
     * @brief While alive, the bound target discards drawing: what a failed layer or scene canvas
     *        holds instead of a binding. Ending it puts back the value from before.
     *
     * Movable, not assignable; a moved-from scope puts back nothing. Scopes end in the reverse
     * order of their creation, as target bindings do.
     */
    class discard_scope {
        public:
            discard_scope();

            discard_scope(discard_scope&& other) noexcept
                : m_previous(other.m_previous), m_owns(std::exchange(other.m_owns, false)) {
            }

            discard_scope& operator=(discard_scope&&) = delete;
            discard_scope(const discard_scope&) = delete;
            discard_scope& operator=(const discard_scope&) = delete;

            ~discard_scope();

        private:
            /// The value before this scope set it.
            bool m_previous;
            /// False once moved from.
            bool m_owns{true};
    };
}
