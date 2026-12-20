/// @file base_scene.hh
/// @brief Abstract base class for all game scenes (gameplay, menus, loading, etc.).

#pragma once

#include <memory>
#include <optional>
#include <cstdint>

#include <sdlpp/events/event_category.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/neutrino_config.h>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/composition.hh>
#include <neutrino/video/painter/layer_id.hh>
#include <neutrino/video/painter/layer_settings.hh>
#include <neutrino/detail/enum.hh>
#if NEUTRINO_WITH_UI
#include <neutrino/ui/ui_id.hh>
#endif

namespace neutrino {
    /// @brief A raw SDL event (keyboard, mouse, window, text input, ...), as delivered to
    ///        @ref base_scene::handle_event and application::event.
    using event = sdlpp::event; // sdlpp-ok

    /// @brief What a scene does to the scenes beneath it on the stack. The bits are
    ///        independent; the scene carrying them is always updated and drawn itself.
    enum class scene_flags : std::uint8_t {
        none         = 0, ///< An overlay: the scenes below keep updating and are drawn.
        hides_below  = 1, ///< The scenes below are not drawn (this scene covers the display).
        pauses_below = 2, ///< The scenes below are not updated: each gets on_pause when it stops
                          ///< being updated and on_resume when it starts again (R29).
        passes_input = 4  ///< The scene sees the live input and the events, and passes them on
                          ///< to the scene below. Input runs from the top down through such
                          ///< scenes and stops at the first scene without this flag; it never
                          ///< reaches a scene paused by pauses_below.
    };

    d_NEUTRINO_PROMOTE_ENUM(scene_flags);

    namespace detail {
        class layer_stack;
        struct scene_context_access;
        class canvas;
        class painter_state_stack;
        class scene_uis;

        /// @brief Destroys a scene's UIs; a scene without UIs, or neutrino without the UI
        ///        subsystem, never has any (R59).
        struct NEUTRINO_EXPORT scene_uis_deleter {
            void operator()(scene_uis* uis) const noexcept;
        };
    }

    class texture;
#if NEUTRINO_WITH_UI
    struct ui_config;
    class ui_context;
#endif

    /// @brief Abstract scene interface with lifecycle hooks and per-frame callbacks.
    /// Scenes are managed in a stack by scenes_manager. An exception from any call into a scene
    /// ends the application in order (R57): it is logged, SDL ends with SDL_APP_FAILURE, and
    /// every scene still gets on_exit.
    class NEUTRINO_EXPORT base_scene {
        friend struct detail::scene_context_access;

        public:
            base_scene();
            virtual ~base_scene();

            /// @brief Called when the scene becomes the active (top) scene.
            virtual void on_enter() {
            }

            /// @brief Called when the scene is removed from the stack.
            virtual void on_exit() {
            }

            /// @brief Called when this scene stops being updated: a scene above it with
            /// scene_flags::pauses_below was pushed, replaced in or pinned. fixed_update stops
            /// until on_resume. A scene that enters the stack under such a scene (below a
            /// pinned one) gets it right after on_enter, so every on_resume follows an
            /// on_pause (R29).
            virtual void on_pause() {
            }

            /// @brief Called when this scene is updated again: no scene above it has
            /// scene_flags::pauses_below any more. A paused scene that leaves the stack gets
            /// on_exit only.
            virtual void on_resume() {
            }

            /// @brief Called with the current render_size() when this scene becomes
            /// active (enter/resume) and whenever the render coordinate space changes
            /// (window resize, fullscreen toggle, HiDPI move). In logical-presentation
            /// mode the render space is constant, so it fires once at activation.
            /// Default: no-op — override to lay out against the render size instead of
            /// polling it every frame.
            virtual void on_resize(dim size);

            /// @brief Fixed-timestep logic update. Called 0..N times per frame with a CONSTANT @p dt
            /// and the frame's @p in input snapshot. The first substep receives input edges;
            /// later substeps receive held state without edges. A frame that runs no substep
            /// keeps its edges (presses, releases, wheel turns) for the next substep that runs,
            /// which gets them with its own frame's input. Covered scenes receive neutral
            /// input, unless every scene above them carries scene_flags::passes_input. This is
            /// where input is polled and state advances.
            virtual void fixed_update(sim_duration dt, const input_snapshot& in) = 0;
            /// @brief Render the scene; called every frame after fixed_update. Draws the latest
            /// committed state -- no time argument and no interpolation factor (for integer-scaled
            /// pixel art, sub-step interpolation would round away anyway).
            virtual void render() = 0;
            /// @brief Handle an SDL event (input, window, etc.).
            virtual void handle_event(const event& ev);
            /// @brief What this scene does to the scenes beneath it (see @ref scene_flags).
            /// Default: `hides_below | pauses_below` -- a full-screen scene. Overlays override it:
            /// a pause menu returns `pauses_below`, a busy spinner returns `none`.
            /// Read when the scene enters the stack (push, replace, pin) and fixed from then on:
            /// it must return the same flags for as long as the scene is there, or the scene
            /// manager fails ENFORCE when it next reads them (R55). A scene that needs other
            /// flags is another scene, pushed, replaced or pinned in its place.
            [[nodiscard]] virtual scene_flags flags() const;

            /**
             * @brief Replaces the scene's compositor, which draws its layers onto its canvas
             *        after each render() (painter.md §2.9). Every scene starts with
             *        default_compositor; `set_compositor(default_compositor)` puts it back. A
             *        scene that declares no layer draws straight onto its canvas, and its
             *        compositor is not called.
             *
             * ENFORCE: @p c is not empty; the scene's compositor is not running.
             */
            void set_compositor(compositor c);
            /// @brief The scene's compositor: to wrap it (a transition), or to put it back later.
            [[nodiscard]] const compositor& get_compositor() const noexcept;

        protected:
            /**
             * @brief Declares a layer of this scene, after the ones declared before it, and
             *        returns its id (painter.md §2.5).
             *
             * Meant for the scene's constructor or member initialisers. The first call also
             * makes the scene's base layer (R31), under every declared one. No texture is taken
             * yet: a layer takes its target at its first push. A scene that declares no layer
             * draws as before, straight onto the bound target, and pays nothing.
             *
             * The layers are pushed with the free push_layer() / pop_layer()
             * (video/painter/layer_ops.hh) during this scene's render(); an id of this scene's is
             * refused while another scene renders.
             */
            [[nodiscard]] layer_id declare_layer(const layer_settings& settings = {});

            /**
             * @brief How the layer @p lid is drawn when the scene's layers are combined: its
             *        style, live (painter.md §2.7).
             *
             * Change it at any time — in fixed_update(), in render() — and the compositor reads
             * it after render(): `style_of(m_world).offset = m_shake.offset();`. Animating it
             * frame by frame is how a layer fades, shakes or turns; nothing is redrawn into the
             * layer. Its first value is layer_settings::style.
             *
             * ENFORCE: the scene declared layers, and @p lid is one of them. The base layer —
             * where drawing with no layer pushed goes — has no style of its own: it is drawn
             * as it is; declare a layer for drawing that must move or fade (R45).
             */
            [[nodiscard]] layer_style& style_of(layer_id lid);

            /**
             * @brief The world point under the render position @p p on the layer @p lid, seen
             *        through @p cam; nothing where @p p is off the layer (decided with the user
             *        2026-12-20).
             *
             * What a game picks with the pointer when its world is drawn into a layer with a
             * size of its own, or one its style places elsewhere: a split-screen view on its
             * destination, a map stretched over part of the screen. The layer's style is undone
             * first, as the default compositor draws it (source, destination, flip, scale,
             * rotation, pivot, offset), which gives the point in the layer's own units; then
             * @p cam, as a draw into the layer applies it:
             * `(q - size / 2) / zoom + target`, the size being the layer's (its own size, or
             * the render size for a layer that mirrors the canvas). On a layer drawn as it is,
             * that is to_world_coords(p, cam). Mesh effects are not undone.
             *
             * @p p is in the scene's render space, as to_render_coords() gives an event's
             * point, and read as the bound target's, as the layer's style is: call it in
             * fixed_update() or handle_event(), or in render() outside a layer with a size of
             * its own. Off the layer is outside the part of it drawn (its source, or all of it),
             * or anywhere while a scale of 0 hides it. The base layer may be named: it is drawn
             * as it is.
             *
             * ENFORCE: the scene declared layers, and @p lid is one of them; @p cam's zoom is
             * finite and positive and its target and rest are finite; the world point is
             * finite.
             */
            [[nodiscard]] std::optional <world_pos> world_under(layer_id lid, render_pos p, const camera& cam) const;

#if NEUTRINO_WITH_UI
            /**
             * @brief Declares a UI of this scene, above the layers and UIs declared before it,
             *        and returns its id (render_model.md R59, <neutrino/ui/ui.hh>).
             *
             * Meant for the scene's constructor or member initialisers, as declare_layer() is:
             * the UI gets a layer of its own, declared now (its style moves, scales or fades the
             * whole UI), and is drawn there after each render(). Events reach the scene's UIs,
             * the topmost first, before its handle_event(), and its fixed_update() gets the
             * input snapshot without what they took.
             *
             * ENFORCE: @p config's scale is finite and positive; as declare_layer().
             */
            [[nodiscard]] ui_id declare_ui(const ui_config& config);
            /// @brief declare_ui() with the default ui_config.
            [[nodiscard]] ui_id declare_ui();

            /// @brief The UI @p id names: to show and close views, to reach its frame (WITH_UI).
            ///        ENFORCE: one of this scene's UIs.
            [[nodiscard]] ui_context& ui(ui_id id);
#endif

        private:
            /// The scene's layers; made by the first declare_layer(), null until then. Reached
            /// by the scene manager through detail::scene_context_access.
            std::unique_ptr <detail::layer_stack> m_layer_stack;
            /// The scene's UIs, on layers of m_layer_stack: made by the first declare_ui(),
            /// null until then, and always without the UI subsystem. After the layers, so it
            /// is destroyed first.
            std::unique_ptr <detail::scene_uis, detail::scene_uis_deleter> m_uis;
            /// The scene's result; made with the scene, its texture taken when first drawn (R41).
            std::unique_ptr <detail::canvas> m_canvas;
            /// Draws the layers onto the canvas after render(); run by detail::scene_frame.
            compositor m_compositor{default_compositor};
            /// The scene's painter state and its saves (R48): current during every call the
            /// scene manager makes into the scene.
            std::unique_ptr <detail::painter_state_stack> m_painter_state_stack;
            /// What flags() returned when the scene entered the stack: its flags while it is
            /// there (R55). Empty until then.
            std::optional <scene_flags> m_flags_on_stack;
            /// Whether the scene manager has it paused: set when it is told on_pause, cleared
            /// when it is told on_resume (R29).
            bool m_paused{false};
    };
}
