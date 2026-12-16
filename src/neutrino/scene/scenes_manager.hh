/// @file scenes_manager.hh
/// @brief Stack-based scene manager that drives the scene lifecycle and frame dispatch.

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <sdlpp/input/keyboard.hh>

#include <neutrino/geometry_types.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/transition.hh>

#include "scene/running_transition.hh"
#include "video/texture/texture_handle.hh"

namespace neutrino {
    namespace detail {
        class ui_state;
    }

    /// @brief Manages a stack of base_scene instances, dispatching lifecycle and frame events.
    /// Input runs from the top down through scene_flags::passes_input scenes. Rendering walks
    /// down to the nearest scene with scene_flags::hides_below, updating to the nearest one with
    /// scene_flags::pauses_below. After every change of the stack or the slot, a scene gets
    /// on_pause when it stops being updated and on_resume when it starts again (R29).
    /// An optional pinned scene sits above the stack: push, pop and replace act below it, and
    /// otherwise it is the topmost scene (kept as the last element of the stack).
    /// A change given a transition (painter.md §2.19) holds the new scene while it runs: no
    /// fixed_update and no input until it ends; it draws over that scene's picture.
    /// A call into a scene that throws leaves the manager: the application ends (R57).
    /// A scene's UIs (R59) are offered each event before the scene, take their share of its
    /// input snapshot, are built before the scenes draw and drawn after the scene's render().
    class scenes_manager {
        public:
            scenes_manager();
            ~scenes_manager();

            /// @brief Push a new scene on top; the scenes it stops updating get on_pause, before
            /// its on_enter. With a transition @p t, if not empty (ENFORCE: not moved from).
            static void push_scene(std::unique_ptr <base_scene>&& scene, transition t = {});
            /// @brief Pop the topmost scene; the scenes updated again get on_resume, after its
            /// on_exit. With a transition @p t, if not empty.
            static void pop_scene(transition t = {});
            /// @brief Replace the topmost scene (pop + push as a single operation). With a
            /// transition @p t, if not empty.
            static void replace_scene(std::unique_ptr <base_scene>&& scene, transition t = {});
            /// @brief Pin a scene above the stack, replacing the pinned scene if there is one.
            static void pin_scene(std::unique_ptr <base_scene>&& scene);
            /// @brief Exit and destroy the pinned scene; a no-op when none is pinned.
            static void unpin_scene();

            /// @brief Push a scene synchronously, bypassing the event queue.
            /// Only safe while no scene callbacks are running; used by
            /// application to install the initial scene before the first frame.
            void push_scene_sync(std::unique_ptr <base_scene>&& scene);

            /// @brief One fixed step: first the running transition's, unless a pinned scene
            ///        with pauses_below stops the stack; if it finished, it ends. Then the scenes
            ///        updated but the one a transition held at the step's start: each gets @p in
            ///        as far as it reaches it, without what the UIs at and above it took, with
            ///        what keep_edges() kept for it added once.
            void fixed_update(sim_duration dt, const input_snapshot& in);
            /// @brief A frame that runs no fixed step: the presses, releases and wheel turns of
            ///        @p in that reach each scene, without what the UIs at and above it took, are
            ///        kept for its next fixed_update(), added to the input of that frame. They add
            ///        up over such frames. A scene that leaves the stack, or that input stops
            ///        reaching, loses what was kept for it.
            void keep_edges(const input_snapshot& in);
            /// @brief Clears the target bound now to black, unless covers_target(), and draws
            ///        the visible scenes into it, bottom to top (painter.md §3.2); a running
            ///        transition over the scene it holds.
            void render();
            /// @brief True when this frame's render() will cover the whole target with an
            ///        opaque copy — the bottom visible scene's canvas, drawn with @c none in
            ///        place — and so does not clear it first (R44). render() clears the target
            ///        itself otherwise, and late if that canvas ends the frame with nothing to
            ///        show.
            [[nodiscard]] bool covers_target() const;
            void handle_event(const sdlpp::event& ev);

            /// @brief Deliver a render-space size change to the active (top) scene and to the
            /// pinned scene.
            /// Called by application when the drawable changes; scene activation
            /// fires on_resize on its own. No-op when the stack is empty.
            void notify_resize(dim size);

            [[nodiscard]] bool empty() const;

            /// @brief Exit all scenes cleanly (called on application shutdown). The application is
            /// ending already: a throwing on_exit is logged and the other scenes still exit.
            void finish();

            static void register_events();

            /// The actions made while no application ran (application members, statics) move
            /// into this application's table. Called by on_ready(), before ready().
            static void setup_actions();

            /// The records of actions still alive move back to the pending table, so an action
            /// that outlives the application (a member, destroyed after on_quit()) is removed
            /// from there, and one that lives on is bound in the next application. Called before
            /// the application scope closes and takes the table with it.
            static void release_actions();

            /// The global actions pressed in @p live fire, once per frame, before the fixed
            /// steps: each takes the press it fires on from the scenes' snapshot (P3.11). No scene
            /// is current while they run. While a UI the input reaches has a text field with the
            /// keyboard, they do not fire on the keys it uses (R59). Returns @p live without the
            /// taken edges, or nothing if none fired (the scenes then get @p live itself).
            [[nodiscard]] std::optional <input_snapshot> fire_global_actions(const input_snapshot& live) const;
        private:
            /// What render() does this frame: the bottom visible scene (the topmost with
            /// hides_below, or the first), whether it draws straight into the target (R44),
            /// and whether its canvas's copy covers the target.
            struct frame_plan {
                std::size_t bottom{0};
                bool direct{false};
                bool covers{false};
            };
            /// The plan of the first @p count scenes of the stack.
            [[nodiscard]] frame_plan plan(std::size_t count) const;
            /// render() of the first @p count scenes of the stack: all of them, or all but the
            /// pinned scene for a transition's old picture.
            void render_scenes(std::size_t count);
            /// The topmost scene with pauses_below, or the first: the scenes from it up are
            /// updated.
            [[nodiscard]] std::size_t update_floor() const;
            /// The lowest scene live input and events reach: from the top down through scenes
            /// with passes_input, never below update_floor(), nor down to a scene a transition
            /// holds: then it may be the stack's size, and no scene gets input.
            [[nodiscard]] std::size_t input_floor() const;

            // The scenes' UIs (R59). Without the UI subsystem no scene has any, and these do
            // what a scene without UIs needs.

            /// Offers @p ev to @p scene's UIs, with the scene's painter state current; true if
            /// one took it: the scene and those under it do not get it.
            [[nodiscard]] bool uis_take(base_scene* scene, const sdlpp::event& ev) const;
            /// Follows SDL's mouse buttons through @p ev (m_mouse_buttons).
            void track_mouse_buttons(const sdlpp::event& ev) noexcept;
            /// The mouse is over something above the UIs of the scenes [from, to).
            void uis_mouse_away(std::size_t from, std::size_t to) const;
            /// Points m_inputs[i] at the input of each scene i from @p floor up: @p in without
            /// what the UIs at and above it took.
            void mask_inputs(const input_snapshot& in, std::size_t floor);
            /// What keep_edges() kept for a scene: the input of the last frame that ran no step,
            /// with the edges of the frames before it since the scene's last fixed_update().
            struct kept_input {
                const base_scene* scene;
                input_snapshot input;
            };
            /// What was kept for @p scene, or null.
            [[nodiscard]] kept_input* kept_for(const base_scene* scene) noexcept;
            /// Before the scenes draw: the UIs of the scenes drawn from @p bottom up to
            /// @p count are built, those below skip the frame, and those of drawn scenes that
            /// events do not reach let go. Those from @p count up are left alone.
            void build_uis(std::size_t bottom, std::size_t count);
            /// @p scene's render(), then its UIs' frames drawn on their layers, inside its frame.
            static void render_with_uis(base_scene* scene);
            /// After the frame: text input runs while a UI the input reaches has a text field
            /// with the keyboard, its input method's area at the caret.
            void update_text_input();
            /// The topmost UI the input reaches whose text field has the keyboard; null if none.
            [[nodiscard]] const detail::ui_state* typing_ui() const;
            /// The blend @p scene's picture is copied with: from its flags alone (R45).
            [[nodiscard]] static blend_mode scene_blend(const base_scene* scene);
            /// One change of the stack or the slot. If @p leaves, the scene at @p at leaves; if
            /// @p entering, it enters at @p at -- as the pinned scene if @p pins. In order: the
            /// flags of the stack as it will be are read (a changed one fails, R55, with nothing
            /// changed); the leaving scene is taken out and exits; the scenes below the topmost
            /// one with pauses_below are not updated, and each whose state changes is told
            /// (R29), on_pause from the top down, then on_resume from the bottom up; the
            /// entering scene goes in and enters, and gets on_pause right after if it entered
            /// paused. @p held, if not null, is the scene a transition holds after the change:
            /// paused, whatever the flags say.
            void change_stack(std::size_t at, bool leaves, std::unique_ptr <base_scene> entering, bool pins,
                              const base_scene* held);

            void apply_push(std::unique_ptr <base_scene>&& scene, transition t);
            void apply_pop(transition t);
            void apply_replace(std::unique_ptr <base_scene>&& scene, transition t);
            void apply_pin(std::unique_ptr <base_scene>&& scene);
            void apply_unpin();
            /// Fire on_resize on the top stack scene (below the pinned one) with the live
            /// render_size().
            void notify_top_resized();
            // ---- transitions (painter.md §2.19) ----------------------------------------------

            /// Before a change of the scenes push, pop and replace act on, given @p t: if
            /// @p keeps_a_scene, takes the old picture with the running transition drawn;
            /// then ends the running transition. The picture is empty without @p t or a scene
            /// kept, and empty if it could not be made (logged): the change then drops @p t.
            [[nodiscard]] detail::old_picture begin_change(const transition& t, bool keeps_a_scene);
            /// After the change: @p t runs over @p scene, if @p picture's texture is live.
            void start_transition(transition t, detail::old_picture picture, base_scene* scene);
            /// The window's last frame, the pinned scene excepted, drawn again: its render
            /// area on the window's pixels, opaque. Its texture is empty or failed if one could
            /// not be made. ENFORCE: no texture is bound, no frame is open.
            [[nodiscard]] detail::old_picture take_old_picture();
            /// Ends the running transition, if any: its picture goes back to the pool and its
            /// scene gets on_resume, unless a pinned scene's pauses_below stops it.
            void end_transition();
            /// The scene a transition holds, or null.
            [[nodiscard]] const base_scene* held() const noexcept;
            /// The index of the scene a transition holds; ENFORCE: one does.
            [[nodiscard]] std::size_t held_index() const;

            /// The scenes push, pop and replace act on: the stack without the pinned scene.
            [[nodiscard]] std::size_t active_count() const noexcept;
            /// The top of those scenes, or nullptr.
            [[nodiscard]] base_scene* active_top() const noexcept;

            std::vector <std::unique_ptr <base_scene>> m_stack;
            /// render()'s lists, kept so a frame allocates nothing: the canvases drawn so far,
            /// for below(), and the canvases to draw into the target.
            std::vector <const texture*> m_below;
            std::vector <detail::canvas*> m_finished;
            /// fixed_update()'s inputs: per scene, the snapshot it gets (mask_inputs()), and
            /// the masked copies they point into.
            std::vector <const input_snapshot*> m_inputs;
            std::vector <input_snapshot> m_masked;
            /// keep_edges()'s inputs, by scene.
            std::vector <kept_input> m_kept;
            /// While a UI's text field has the keyboard: text input, and the area last given.
            std::optional <sdlpp::text_input_session> m_text_input;
            std::optional <rect> m_text_area;
            /// The mouse buttons SDL holds down (SDL_BUTTON_MASK), as of the last mouse event:
            /// followed here, where every event passes, for the UIs, which see only those
            /// offered to them.
            std::uint32_t m_mouse_buttons{0};
            bool m_pinned = false; ///< m_stack.back() is the pinned scene
            /// The running transition: the active top scene is the one it holds.
            std::optional <detail::running_transition> m_transition;
    };
}
