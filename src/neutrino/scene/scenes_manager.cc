//
// Created by igor on 04/03/2026.
//

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>
#include <sdlpp/events/events.hh>
#include <sdlpp/video/window.hh>
#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/device.hh>
#include "scenes_manager.hh"
#include "scene_context_access.hh"
#include "scene_frame.hh"
#include "services/service_access.hh"
#include "services/service_locator.hh"
#include "video/draw_failures.hh"
#include "video/painter/canvas.hh"
#include "video/painter/composite_draw.hh"
#include "video/painter/layer_stack.hh"
#include "video/painter/painter_context.hh"
#include "video/painter/painter_state_stack.hh"
#include "video/texture/target_geometry.hh"
#include "video/texture/texture_allocator.hh"
#include "events/event_types.hh"
#include "input/action_tables.hh"
#if NEUTRINO_WITH_UI
#include "ui/scene_uis.hh"
#include "ui/ui_state.hh"
#endif

namespace neutrino {

    enum scene_manager_events : std::int32_t {
        PUSH_SCENE,
        POP_SCENE,
        REPLACE_SCENE,
        PIN_SCENE,
        UNPIN_SCENE
    };

    using events = custom_event<scene_manager_events>;

    static bool s_scenes_manager_initialized = false;

    // Pending transitions outlive a consumed event when an application replaces
    // scene dispatch. Keep ownership here until dispatch or finish(), not in SDL.
    static std::mutex s_pending_mutex;
    static std::unordered_map <base_scene*, std::unique_ptr <base_scene>> s_pending_scenes;

    // The transitions given to queued changes, as their scenes are, keyed by address: the
    // event carries it in data2 (null: none).
    static std::unordered_map <transition*, std::unique_ptr <transition>> s_pending_transitions;

    static std::unique_ptr <base_scene> take_pending_scene(void* id) {
        const std::lock_guard lock(s_pending_mutex);
        auto node = s_pending_scenes.extract(static_cast <base_scene*>(id));
        return node.empty() ? nullptr : std::move(node.mapped());
    }

    // Keeps @p t until its change is applied; its key, or null for none.
    static void* keep_pending_transition(transition t) {
        if (!t) {
            return nullptr;
        }
        auto held = std::make_unique <transition>(std::move(t));
        transition* const id = held.get();
        const std::lock_guard lock(s_pending_mutex);
        s_pending_transitions.emplace(id, std::move(held));
        return id;
    }

    // The transition kept under @p id; none for null.
    static transition take_pending_transition(void* id) {
        if (id == nullptr) {
            return {};
        }
        const std::lock_guard lock(s_pending_mutex);
        auto node = s_pending_transitions.extract(static_cast <transition*>(id));
        return node.empty() ? transition{} : std::move(*node.mapped());
    }


    // Runs @p call — a call into @p scene — with the scene's painter state current (R48): what
    // it sets stays the scene's, and a push it leaves fails, naming @p what, after it is
    // undone. The state current before comes back afterwards, also when the call throws.
    template<class Call>
    static void as_current(base_scene* scene, const char* what, Call&& call) {
        detail::painter_state_stack::current_scope current(
            *detail::scene_context_access::painter_state_stack_of(scene));
        std::forward <Call>(call)();
        current.finish(what);
    }

    // Adds to @p into the edges of @p earlier, the input of a frame that ran no fixed step: its
    // presses, releases and wheel turns. Held state, axes, modifiers and the pointer stay
    // @p into's, the later frame's. A key pressed then and released since shows pressed,
    // released and not held, as a tap within one frame does. A pad's edges count while it is
    // connected in @p into.
    static void add_edges(input_snapshot& into, const input_snapshot& earlier) noexcept {
        const auto merged = [](button_state now, button_state then) {
            return button_state{now.pressed || then.pressed, now.released || then.released, now.held};
        };
        for (std::size_t i = 0; i < input_snapshot::max_scancodes; ++i) {
            const auto scan = static_cast <key>(i);
            const button_state then = earlier.key(scan);
            if (then.pressed || then.released) {
                into.set_key(scan, merged(into.key(scan), then));
            }
        }
        for (const auto b : {mouse_button::left, mouse_button::middle, mouse_button::right,
                             mouse_button::x1, mouse_button::x2}) {
            into.set_mouse(b, merged(into.mouse(b), earlier.mouse(b)));
        }
        into.set_wheel(into.wheel() + earlier.wheel());
        for (int slot = 0; slot < static_cast <int>(input_snapshot::max_gamepad_slots); ++slot) {
            if (!into.gamepad_connected(slot)) {
                continue;
            }
            const auto& then = earlier.gamepad(slot);
            for (std::size_t b = 0; b < input_snapshot::max_gamepad_buttons; ++b) {
                if (then.pressed.test(b) || then.released.test(b)) {
                    const auto button = static_cast <pad_button>(b);
                    into.set_gamepad_button(slot, button, merged(into.gamepad_button_state(slot, button),
                                                                 button_state{then.pressed.test(b),
                                                                              then.released.test(b), false}));
                }
            }
        }
    }

    static void queue_scene(scene_manager_events code, std::unique_ptr <base_scene> scene, transition t = {}) {
        ENFORCE(scene != nullptr);
        auto* scene_ptr = scene.get();
        {
            const std::lock_guard lock(s_pending_mutex);
            s_pending_scenes.emplace(scene.get(), std::move(scene));
        }
        void* transition_id = nullptr;
        try {
            transition_id = keep_pending_transition(std::move(t));
            events::push(code, scene_ptr, transition_id);
        } catch (...) {
            auto discarded = take_pending_scene(scene_ptr);
            auto dropped = take_pending_transition(transition_id);
            throw;
        }
    }

    scenes_manager::scenes_manager() {
        ENFORCE(!s_scenes_manager_initialized);
        s_scenes_manager_initialized = true;
    }

    scenes_manager::~scenes_manager() {
        s_scenes_manager_initialized = false;
    }

    void scenes_manager::push_scene(std::unique_ptr <base_scene>&& scene, transition t) {
        queue_scene(PUSH_SCENE, std::move(scene), std::move(t));
    }

    void scenes_manager::pop_scene(transition t) {
        void* const transition_id = keep_pending_transition(std::move(t));
        try {
            events::push(POP_SCENE, nullptr, transition_id);
        } catch (...) {
            auto dropped = take_pending_transition(transition_id);
            throw;
        }
    }

    void scenes_manager::pin_scene(std::unique_ptr <base_scene>&& scene) {
        queue_scene(PIN_SCENE, std::move(scene));
    }

    void scenes_manager::unpin_scene() {
        events::push(UNPIN_SCENE, nullptr, nullptr);
    }

    void scenes_manager::replace_scene(std::unique_ptr <base_scene>&& scene, transition t) {
        queue_scene(REPLACE_SCENE, std::move(scene), std::move(t));
    }

    void scenes_manager::push_scene_sync(std::unique_ptr <base_scene>&& scene) {
        apply_push(std::move(scene), {});
    }

    void scenes_manager::finish() {
        // Remove queued transition notifications, then reclaim pending scenes,
        // including requests whose events were ignored by an application override.
        events::drain();
        {
            decltype(s_pending_scenes) discarded;
            decltype(s_pending_transitions) dropped;
            {
                const std::lock_guard lock(s_pending_mutex);
                discarded.swap(s_pending_scenes);
                dropped.swap(s_pending_transitions);
            }
            // Destroy outside the lock: scene destructors can call engine services.
        }
        // A running transition ends without its scene resumed: every scene exits next. Its
        // old picture goes back to the pool while there is one.
        m_transition.reset();
        // Text input ends with the UIs that wanted it, before the window goes.
        m_text_input.reset();
        m_text_area.reset();
        // Orderly teardown of the scene stack (top to bottom).
        //
        // The one place a throwing scene does not end the application (R57): the application is
        // ending already. Each on_exit is guarded INDIVIDUALLY and the scene is popped either way. A single throw
        // used to escape this loop with that scene and everything under it still on the stack --
        // and shutdown continues regardless, so the application's own teardown would then release
        // assets those surviving scenes still reference, leaving them to be destroyed later
        // against dead services. One scene failing to exit cleanly must not strand the rest.
        while (!m_stack.empty()) {
            try {
                base_scene* const scene = m_stack.back().get();
                as_current(scene, "on_exit", [scene] { scene->on_exit(); });
            } catch (const std::exception& e) {
                LOG_ERROR("Scene on_exit threw during shutdown:", e.what());
            } catch (...) {
                LOG_ERROR("Scene on_exit threw an unknown exception during shutdown");
            }
            m_stack.pop_back(); // pop regardless: the stack must be empty when finish() returns
        }
        m_pinned = false;
        m_kept.clear();
    }

    void scenes_manager::register_events() {
        events::init();
    }

    void scenes_manager::setup_actions() {
        detail::adopt_pending_actions();
    }

    void scenes_manager::release_actions() {
        detail::return_actions();
    }

    std::optional <input_snapshot> scenes_manager::fire_global_actions(const input_snapshot& live) const {
#if NEUTRINO_WITH_UI
        if (const detail::ui_state* const field = typing_ui()) {
            // The keys the field uses reach it, not the global actions. The scenes get the live
            // input without the edges that fired: the field's UI takes its keys from its own
            // scene and those below, and a scene above it sees them.
            input_snapshot view = live;
            field->mask_field_keys(view);
            return detail::current_action_table().fire_globals(live, view);
        }
#endif
        return detail::current_action_table().fire_globals(live);
    }

    std::size_t scenes_manager::active_count() const noexcept {
        return m_stack.size() - (m_pinned ? 1 : 0);
    }

    base_scene* scenes_manager::active_top() const noexcept {
        const std::size_t n = active_count();
        return n == 0 ? nullptr : m_stack[n - 1].get();
    }

    // The flags @p scene entered the stack with (R55); ENFORCE: its flags() still returns them.
    // A scene that changed them ends the application, as a scene that throws does (R57).
    static scene_flags flags_of(const base_scene& scene) {
        return detail::scene_context_access::flags_of(scene);
    }

    void scenes_manager::change_stack(std::size_t at, bool leaves, std::unique_ptr <base_scene> entering,
                                      bool pins, const base_scene* held) {
        using access = detail::scene_context_access;
        // 1. The flags of the stack as it will be, read before anything changes: a scene whose
        //    flags() changed (R55) ends the application with the stack as it was.
        if (entering) {
            access::fix_flags(*entering);
        }
        std::vector <const base_scene*> next;
        next.reserve(m_stack.size() + 1);
        for (std::size_t i = 0; i <= m_stack.size(); i++) {
            if (i == at && entering) {
                next.push_back(entering.get());
            }
            if (i < m_stack.size() && !(i == at && leaves)) {
                next.push_back(m_stack[i].get());
            }
        }
        // Updated: the topmost scene with pauses_below and everything above it.
        std::size_t first_updated = 0;
        for (std::size_t i = next.size(); i-- > 0;) {
            if (has(flags_of(*next[i]), scene_flags::pauses_below)) {
                first_updated = i;
                break;
            }
        }

        // 2. The leaving scene is taken out of the stack, so nothing draws or updates it while
        //    it exits, then exits. One whose on_exit throws is gone too.
        if (leaves) {
            if (m_pinned && at + 1 == m_stack.size()) {
                m_pinned = false;
            }
            const std::unique_ptr <base_scene> leaving = std::move(m_stack[at]);
            m_stack.erase(m_stack.begin() + static_cast <std::ptrdiff_t>(at));
            base_scene* const scene = leaving.get();
            // What was kept for it goes with it: a scene made later at its address gets none.
            std::erase_if(m_kept, [scene](const kept_input& k) { return k.scene == scene; });
            as_current(scene, "on_exit", [scene] { scene->on_exit(); });
        }

        // 3. The scenes whose state changes are told (R29): on_pause from the top down, then
        //    on_resume from the bottom up. Neither the leaving scene nor the entering one is on
        //    the stack meanwhile, so a screenshot() taken in on_pause shows only entered scenes.
        //    A scene on the stack now at @p i is at i + 1 in the next stack from @p at up, when
        //    a scene enters there. A scene a transition holds is paused, whatever the flags say.
        const auto paused_next = [&](std::size_t i) {
            return (entering && i >= at ? i + 1 : i) < first_updated || m_stack[i].get() == held;
        };
        for (std::size_t i = m_stack.size(); i-- > 0;) {
            base_scene* const scene = m_stack[i].get();
            if (paused_next(i) && !access::paused(*scene)) {
                access::set_paused(*scene, true);
                as_current(scene, "on_pause", [scene] { scene->on_pause(); });
            }
        }
        for (std::size_t i = 0; i < m_stack.size(); i++) {
            base_scene* const scene = m_stack[i].get();
            if (!paused_next(i) && access::paused(*scene)) {
                access::set_paused(*scene, false);
                as_current(scene, "on_resume", [scene] { scene->on_resume(); });
            }
        }

        // 4. The entering scene goes in and enters. One that enters paused (below a pinned
        //    scene that pauses, or held by a transition) gets on_pause right after on_enter, so
        //    every on_resume follows an on_pause.
        if (entering) {
            base_scene* const scene = entering.get();
            access::set_paused(*scene, at < first_updated || scene == held);
            m_stack.insert(m_stack.begin() + static_cast <std::ptrdiff_t>(at), std::move(entering));
            if (pins) {
                m_pinned = true;
            }
            as_current(scene, "on_enter", [scene] { scene->on_enter(); });
            if (access::paused(*scene)) {
                as_current(scene, "on_pause", [scene] { scene->on_pause(); });
            }
        }
    }

    blend_mode scenes_manager::scene_blend(const base_scene* scene) {
        // The scene's flags are the only source (painter.md §2.3, R45): a full-screen scene is
        // a plain copy, an overlay is blended over what is below. A transparent window shows
        // what its alpha says: a none copy would leave see-through what the scene left empty,
        // where the cleared window was opaque black, so there every scene blends.
        const sdlpp::window* window = service_locator::instance().maybe_window(); // sdlpp-ok: internal
        const bool see_through = window != nullptr
                && (window->get_flags() & sdlpp::window_flags::transparent) != sdlpp::window_flags::none; // sdlpp-ok: internal
        return has(flags_of(*scene), scene_flags::hides_below) && !see_through ? blend_mode::none : blend_mode::blend;
    }

    void scenes_manager::apply_push(std::unique_ptr <base_scene>&& scene, transition t) {
        // on_pause / on_resume follow pauses_below: they tell a scene that its fixed_update stops
        // and starts again. A scene without pauses_below (e.g. busy_scene) leaves the scenes
        // below running, so they must NOT receive on_pause, otherwise any refresh logic wired to
        // on_resume would fire every time the overlay is dismissed -- spawning duplicate
        // background syncs during in-flight async work. hides_below is irrelevant here: a hidden
        // scene that still updates is not paused. The new scene goes on top of the stack, below
        // the pinned scene if there is one. With a transition it is held (painter.md §2.19).
        detail::texture_handle picture = begin_change(t, /*keeps_a_scene=*/true);
        base_scene* const next = scene.get();
        change_stack(active_count(), /*leaves=*/false, std::move(scene), /*pins=*/false,
                     picture ? next : nullptr);
        start_transition(std::move(t), std::move(picture), next);
        // The pushed scene is active now: size it once here so it never has to poll the render
        // size.
        notify_top_resized();
    }

    void scenes_manager::apply_pop(transition t) {
        ENFORCE(active_count() > 0, "pop_scene: the stack has no scene to pop");
        // With a transition, the scene the pop uncovers is held; with none, the transition is
        // dropped.
        detail::texture_handle picture = begin_change(t, /*keeps_a_scene=*/active_count() > 1);
        base_scene* const uncovered = active_count() > 1 ? m_stack[active_count() - 2].get() : nullptr;
        change_stack(active_count() - 1, /*leaves=*/true, nullptr, /*pins=*/false,
                     picture ? uncovered : nullptr);
        start_transition(std::move(t), std::move(picture), uncovered);
        notify_top_resized();
    }

    void scenes_manager::apply_replace(std::unique_ptr <base_scene>&& scene, transition t) {
        ENFORCE(active_count() > 0, "replace_scene: the stack has no scene to replace");
        detail::texture_handle picture = begin_change(t, /*keeps_a_scene=*/true);
        base_scene* const next = scene.get();
        change_stack(active_count() - 1, /*leaves=*/true, std::move(scene), /*pins=*/false,
                     picture ? next : nullptr);
        start_transition(std::move(t), std::move(picture), next);
        notify_top_resized();
    }

    void scenes_manager::apply_pin(std::unique_ptr <base_scene>&& scene) {
        // Pinning replaces the pinned scene, if any, in one change: the scenes below are told
        // only what changes for them.
        const bool replaces = m_pinned;
        change_stack(replaces ? m_stack.size() - 1 : m_stack.size(), replaces, std::move(scene), /*pins=*/true,
                     held());
        base_scene* const pinned = m_stack.back().get();
        const dim size = render_size();
        as_current(pinned, "on_resize", [pinned, size] { pinned->on_resize(size); });
    }

    void scenes_manager::apply_unpin() {
        if (!m_pinned) {
            return;
        }
        change_stack(m_stack.size() - 1, /*leaves=*/true, nullptr, /*pins=*/false, held());
    }

    // ---- transitions (painter.md §2.19) -----------------------------------------------------

    detail::texture_handle scenes_manager::begin_change(const transition& t, bool keeps_a_scene) {
        // The old picture first, as the screen shows it: with the running transition drawn.
        detail::texture_handle picture;
        if (t && keeps_a_scene) {
            picture = take_old_picture();
            if (!picture) {
                // The texture's failure is logged and counted where it was made.
                LOG_ERROR("a transition's old picture could not be made: the scene changes without it");
            }
        }
        end_transition();
        return picture;
    }

    void scenes_manager::start_transition(transition t, detail::texture_handle picture, base_scene* scene) {
        if (t && picture && scene != nullptr) {
            m_transition.emplace(std::move(t), std::move(picture), scene);
        }
    }

    detail::texture_handle scenes_manager::take_old_picture() {
        ENFORCE(!detail::scene_frame::rendering(), "a scene change inside a scene's render() or compositor");
        ENFORCE(!get_renderer().has_texture_target(),
                "a scene change with a transition while a texture is bound: the window must be the target");
        // The window: its size, its mapping of render space and where that puts the render area.
        const detail::pixel_mapping window = detail::pixel_mapping::of_bound_target();
        // The scenes, the pinned one excepted, drawn again as screenshot() draws them: into a
        // texture like the window, on the same pixels (R42).
        detail::texture_handle shot;
        {
            auto into_shot = detail::bind_pooled(shot, {window.target.size, colors::black}, true, window.target);
            if (!into_shot) {
                return shot;                   // could not be made (logged)
            }
            render_scenes(active_count());
        }
        // Its render area, opaque: where a scene left a pixel transparent the window shows
        // black, so does the picture. The shot's premultiplied colour, blended over black.
        const dim size{static_cast <int>(std::lround(window.area.w)), static_cast <int>(std::lround(window.area.h))};
        detail::texture_handle picture;
        {
            auto into_picture = detail::bind_pooled(picture, {size, colors::black}, true, detail::target_geometry{size});
            if (!into_picture) {
                return picture;                // could not be made (logged)
            }
            texture& t = shot.get();
            const sdlpp::rect <float> at{-window.area.x, -window.area.y, // sdlpp-ok: internal
                                         static_cast <float>(window.target.size.width),
                                         static_cast <float>(window.target.size.height)};
            if (!detail::apply_style_modulation(t, layer_style{.blend = blend_mode::blend})
                || !get_renderer().copy(t.native(), std::nullopt, at).has_value()) {
                detail::count_draw_failure();
            }
        }
        return picture;
    }

    void scenes_manager::end_transition() {
        if (!m_transition) {
            return;
        }
        base_scene* const scene = m_transition->scene();
        const std::size_t at = held_index();
        m_transition.reset();                  // the old picture goes back to the pool
        // Resumed, unless the flags stop it: a pinned scene with pauses_below.
        using access = detail::scene_context_access;
        if (at >= update_floor() && access::paused(*scene)) {
            access::set_paused(*scene, false);
            as_current(scene, "on_resume", [scene] { scene->on_resume(); });
        }
    }

    const base_scene* scenes_manager::held() const noexcept {
        return m_transition ? m_transition->scene() : nullptr;
    }

    std::size_t scenes_manager::held_index() const {
        ENFORCE(m_transition.has_value(), "no transition runs");
        const auto it = std::ranges::find(m_stack, m_transition->scene(), &std::unique_ptr <base_scene>::get);
        ENFORCE(it != m_stack.end(), "the scene a transition holds is not on the stack");
        return static_cast <std::size_t>(it - m_stack.begin());
    }

    void scenes_manager::notify_top_resized() {
        if (base_scene* top = active_top()) {
            const dim size = render_size();
            as_current(top, "on_resize", [top, size] { top->on_resize(size); });
        }
    }

    void scenes_manager::notify_resize(dim size) {
        if (base_scene* top = active_top()) {
            as_current(top, "on_resize", [top, size] { top->on_resize(size); });
        }
        if (m_pinned) {
            base_scene* const pinned = m_stack.back().get();
            as_current(pinned, "on_resize", [pinned, size] { pinned->on_resize(size); });
        }
    }

    void scenes_manager::fixed_update(sim_duration dt, const input_snapshot& in) {
        if (m_stack.empty()) return;

        // Propagate the fixed-step update to every scene from the topmost pauses_below one
        // upward. This is independent of render(), which walks to hides_below instead. Scenes
        // beneath an overlay without pauses_below (e.g. busy_scene) stay alive: their
        // async_task::poll() keeps running, so completion callbacks fire while a spinner is
        // shown on top.
        const size_t index = update_floor();
        // Live input runs from the top scene down through scenes with passes_input and stops at
        // the first scene without it -- or at the topmost pauses_below scene, since a paused
        // scene gets no input. Raw events follow the same chain (handle_event). Every other
        // covered scene keeps updating (that is the point of running it under an overlay) but
        // must not act on the pointer or buttons: handing it the real snapshot would let a
        // background scene react to clicks *through* a modal or busy overlay. It gets a neutral
        // snapshot -- nothing held, nothing pressed, pointer off-screen. A scene the input
        // reaches gets it without what its UIs and those above took (R59).
        const size_t floor = input_floor();

        // A running transition's step comes first, unless a pinned scene with pauses_below
        // stops the stack, and the scene it holds stops with it (painter.md §2.19). If it
        // finished, it ends: its scene is resumed, but is updated and gets input only from the
        // next step, as the floors above were read with it held.
        const base_scene* const held_now = held();
        if (m_transition && held_index() >= index) {
            m_transition->update(dt);
            if (m_transition->finished()) {
                end_transition();
            }
        }
        mask_inputs(in, floor);

        // A scene the input reaches gets what frames without a step kept for it (keep_edges())
        // added once, here; the others lose it.
        static constexpr input_snapshot no_input{};
        std::optional <input_snapshot> with_kept;
        for (size_t i = index; i < m_stack.size(); i++) {
            base_scene* const scene = m_stack[i].get();
            if (scene == held_now) {
                continue;                      // held: no fixed_update
            }
            const input_snapshot* input = i >= floor ? m_inputs[i] : &no_input;
            if (const kept_input* kept = i >= floor ? kept_for(scene) : nullptr) {
                with_kept = *input;
                add_edges(*with_kept, kept->input);
                input = &*with_kept;
            }
            as_current(scene, "fixed_update", [scene, dt, input] { scene->fixed_update(dt, *input); });
        }
        m_kept.clear();
    }

    void scenes_manager::keep_edges(const input_snapshot& in) {
        if (m_stack.empty()) return;
        // The input each scene would get in a step of this frame, as fixed_update() masks it:
        // what the UIs took is decided by this frame's events.
        const size_t floor = input_floor();
        mask_inputs(in, floor);
        for (size_t i = 0; i < m_stack.size(); i++) {
            const base_scene* const scene = m_stack[i].get();
            kept_input* const kept = kept_for(scene);
            if (i < floor) {
                // Input does not reach it: what was kept for it is lost, as in fixed_update().
                if (kept != nullptr) {
                    std::erase_if(m_kept, [scene](const kept_input& k) { return k.scene == scene; });
                }
            } else if (kept != nullptr) {
                input_snapshot latest = *m_inputs[i];
                add_edges(latest, kept->input);
                kept->input = latest;
            } else {
                m_kept.push_back(kept_input{scene, *m_inputs[i]});
            }
        }
    }

    scenes_manager::kept_input* scenes_manager::kept_for(const base_scene* scene) noexcept {
        const auto it = std::ranges::find(m_kept, scene, &kept_input::scene);
        return it == m_kept.end() ? nullptr : &*it;
    }

    size_t scenes_manager::update_floor() const {
        for (size_t i = m_stack.size(); i-- > 0;) {
            if (has(flags_of(*m_stack[i]), scene_flags::pauses_below)) {
                return i;
            }
        }
        return 0;
    }

    size_t scenes_manager::input_floor() const {
        ENFORCE(!m_stack.empty(), "input_floor of an empty scene stack");
        const size_t index = update_floor();
        size_t floor = m_stack.size() - 1;
        while (floor > index && has(flags_of(*m_stack[floor]), scene_flags::passes_input)) {
            --floor;
        }
        // Not down to a scene a transition holds: above it, or past the top if it is the top.
        if (m_transition) {
            floor = std::max(floor, held_index() + 1);
        }
        return floor;
    }

    scenes_manager::frame_plan scenes_manager::plan(std::size_t count) const {
        frame_plan p;
        if (count == 0) {
            return p;
        }
        // Every scene from the topmost hides_below one upward is drawn, bottom to top.
        for (size_t i = count; i-- > 0;) {
            if (has(flags_of(*m_stack[i]), scene_flags::hides_below)) {
                p.bottom = i;
                break;
            }
        }
        base_scene* const bottom = m_stack[p.bottom].get();
        if (!has(flags_of(*bottom), scene_flags::hides_below)) {
            return p;                          // an overlay at the bottom: through its canvas
        }
        const detail::canvas* canvas = detail::scene_context_access::canvas_of(bottom);
        if (!canvas) {
            return p;
        }
        // Straight into the target (R44) when the canvas would only copy the scene: no layers,
        // an every-frame canvas, and nothing above that can read below() — only a compositor
        // of a scene's own can. A canvas is always copied as it is (R45).
        bool direct = detail::shortcuts().bottom_scene_into_target
                      && detail::scene_context_access::layer_stack_of(bottom) == nullptr
                      && canvas->redraw() == redraw_mode::every_frame;
        for (size_t i = p.bottom + 1; direct && i < count; i++) {
            base_scene* const above = m_stack[i].get();
            if (detail::scene_context_access::layer_stack_of(above) != nullptr
                && !detail::is_default_compositor(*detail::scene_context_access::compositor_of(above))) {
                direct = false;
            }
        }
        p.direct = direct;
        // Otherwise its none copy writes every pixel of the target.
        p.covers = !direct && scene_blend(bottom) == blend_mode::none;
        return p;
    }

    bool scenes_manager::covers_target() const {
        return plan(m_stack.size()).covers;
    }

    void scenes_manager::render() {
        render_scenes(m_stack.size());
        update_text_input();
    }

    void scenes_manager::render_scenes(std::size_t count) {
        // Nothing is left current from before the frame, nor after it (painter.md §3.1): what
        // a scope that ended out of order left is reset, logged and counted.
        struct idle_check {
            idle_check() noexcept { detail::check_idle("before a frame"); }
            ~idle_check() { detail::check_idle("after a frame"); }
            idle_check(const idle_check&) = delete;
            idle_check& operator=(const idle_check&) = delete;
        } const idle;

        // The target is cleared here, once, to black — unless the bottom scene's canvas will
        // cover it with an opaque copy (R44). Then it is cleared only if nothing ends up
        // covering it, or if that scene has no layers, its canvas could not be made and its
        // render() draws straight into the target: until the copies, nothing else is drawn
        // there.
        auto& r = get_renderer();
        bool cleared = false;
        const auto clear_once = [&] {
            if (!cleared) {
                cleared = true;
                const sdlpp::renderer::draw_color_guard black(r, colors::black); // sdlpp-ok: internal
                (void) r.clear();
            }
        };
        const auto bottom_shows = [this] {
            return !m_finished.empty() && m_finished.front() && m_finished.front()->has_content();
        };

        // The canvases drawn so far, bottom to top: what each scene's compositor sees below,
        // and what is drawn into the target at the end. Members, so a frame allocates nothing.
        std::vector <const texture*>& below = m_below;
        std::vector <detail::canvas*>& finished = m_finished;
        below.clear();
        finished.clear();
        const frame_plan p = plan(count);
        if (!p.covers) {
            clear_once();
        }
        if (count == 0) {
            return;
        }
        const size_t index = p.bottom;

        // A scene hidden under one with hides_below gives back the textures of its every-frame
        // canvas and layers (R41), first, so the scenes drawn this frame can reuse them.
        for (size_t i = 0; i < index; i++) {
            base_scene* const hidden = m_stack[i].get();
            if (detail::canvas* canvas = detail::scene_context_access::canvas_of(hidden)) {
                canvas->release_every_frame();
            }
            if (detail::layer_stack* layers = detail::scene_context_access::layer_stack_of(hidden)) {
                layers->release_every_frame();
            }
        }

        // The UIs' views, after the fixed steps and before any scene draws (R59).
        build_uis(index, count);

        for (size_t i = index; i < count; i++) {
            base_scene* const scene = m_stack[i].get();
            {
                // The scene draws onto its canvas, or into its layers, which its compositor then
                // combines onto the canvas; the free push_layer / pop_layer reach them meanwhile.
                // The bottom scene may draw straight into the target (R44), and does if its
                // canvas cannot be made: its picture is the first there. Any other scene's failed
                // canvas discards its drawing (painter.md §3.6). If render() or the compositor
                // throws, the frame unwinds and the application ends (R57). A running transition
                // draws over the picture of the scene it holds, in its frame (painter.md §2.19).
                const auto onto = i != index ? detail::frame_target::canvas
                                  : p.direct ? detail::frame_target::bound_target
                                             : detail::frame_target::canvas_or_bound_target;
                const detail::running_transition* const over =
                    m_transition && m_transition->scene() == scene ? &*m_transition : nullptr;
                detail::scene_frame frame(scene, below, onto, over);
                if (i == index && frame.draws_into_target()) {
                    clear_once();              // its drawing lands in the target: clear it first
                }
                render_with_uis(scene);
                frame.finish();
            }
            detail::canvas* canvas = detail::scene_context_access::canvas_of(scene);
            if (canvas) {
                canvas->set_blend(scene_blend(scene));
            }
            finished.push_back(canvas);
            if (canvas && canvas->has_content()) {
                below.push_back(canvas->get());
            }
        }

        // The canvases into the target bound now, bottom to top (painter.md §3.2).
        if (!bottom_shows()) {
            clear_once();
        }
        detail::draw_canvases(finished);
    }

    void scenes_manager::handle_event(const sdlpp::event& ev) {
        if (sdlpp::event_registry::is_custom(ev.type())) {
            auto* ue = ev.as <sdlpp::user_event>();
            auto type = static_cast <uint32_t>(ue->type);
            if (type == events::category()) {
                if (ue->code == PUSH_SCENE) {
                    auto scene = take_pending_scene(ue->data1);
                    auto t = take_pending_transition(ue->data2);
                    ENFORCE(scene != nullptr);
                    apply_push(std::move(scene), std::move(t));
                } else if (ue->code == POP_SCENE) {
                    apply_pop(take_pending_transition(ue->data2));
                } else if (ue->code == REPLACE_SCENE) {
                    auto scene = take_pending_scene(ue->data1);
                    auto t = take_pending_transition(ue->data2);
                    ENFORCE(scene != nullptr);
                    apply_replace(std::move(scene), std::move(t));
                } else if (ue->code == PIN_SCENE) {
                    auto scene = take_pending_scene(ue->data1);
                    ENFORCE(scene != nullptr);
                    apply_pin(std::move(scene));
                } else if (ue->code == UNPIN_SCENE) {
                    apply_unpin();
                } else {
                    THROW_DEFAULT("Should not be here");
                }
                return;
            }
        }
        track_mouse_buttons(ev);
        if (!m_stack.empty()) {
            // Events follow the same chain as the live input in fixed_update: from the top down
            // through passes_input scenes, never past a pauses_below one. A scene's UIs see each
            // first (R59): what one takes goes no further.
            const size_t floor = input_floor();
            for (size_t i = m_stack.size(); i-- > floor;) {
                base_scene* const scene = m_stack[i].get();
                if (uis_take(scene, ev)) {
                    if (ev.as <sdlpp::mouse_motion_event>() != nullptr) {
                        uis_mouse_away(floor, i);
                    }
                    break;
                }
                as_current(scene, "handle_event", [scene, &ev] { scene->handle_event(ev); });
            }
        }
    }

    // ---- the scenes' UIs (R59) ------------------------------------------------------------

    void scenes_manager::track_mouse_buttons(const sdlpp::event& ev) noexcept {
        if (const auto* m = ev.as <sdlpp::mouse_motion_event>()) {
            m_mouse_buttons = static_cast <std::uint32_t>(m->state);
        } else if (const auto* b = ev.as <sdlpp::mouse_button_event>()) {
            if (b->button >= 1 && b->button <= 32) {
                const std::uint32_t mask = 1u << (b->button - 1);
                m_mouse_buttons = b->down ? (m_mouse_buttons | mask) : (m_mouse_buttons & ~mask);
            }
        }
    }

    bool scenes_manager::uis_take(base_scene* scene, const sdlpp::event& ev) const {
#if NEUTRINO_WITH_UI
        detail::scene_uis* const uis = detail::scene_context_access::uis_of(scene);
        if (uis == nullptr) {
            return false;
        }
        bool taken = false;
        const std::uint32_t held = m_mouse_buttons;
        as_current(scene, "a UI's input", [uis, &ev, held, &taken] { taken = uis->offer(ev, held); });
        return taken;
#else
        (void) scene;
        (void) ev;
        return false;
#endif
    }

    void scenes_manager::uis_mouse_away(size_t from, size_t to) const {
#if NEUTRINO_WITH_UI
        for (size_t i = from; i < to; i++) {
            if (detail::scene_uis* const uis = detail::scene_context_access::uis_of(m_stack[i].get())) {
                uis->mouse_away();
            }
        }
#else
        (void) from;
        (void) to;
#endif
    }

    void scenes_manager::mask_inputs(const input_snapshot& in, size_t floor) {
        m_inputs.assign(m_stack.size(), nullptr);
        m_masked.clear();
        // One copy at most per scene: no reallocation, so the pointers into it stay good.
        m_masked.reserve(m_stack.size());
        const input_snapshot* live = &in;
        for (size_t i = m_stack.size(); i-- > floor;) {
#if NEUTRINO_WITH_UI
            if (const detail::scene_uis* const uis = detail::scene_context_access::uis_of(m_stack[i].get())) {
                m_masked.push_back(*live);
                uis->mask(m_masked.back());
                live = &m_masked.back();
            }
#endif
            m_inputs[i] = live;
        }
    }

    void scenes_manager::build_uis(size_t bottom, size_t count) {
#if NEUTRINO_WITH_UI
        const size_t floor = input_floor();
        for (size_t i = 0; i < count; i++) {
            base_scene* const scene = m_stack[i].get();
            detail::scene_uis* const uis = detail::scene_context_access::uis_of(scene);
            if (uis == nullptr) {
                continue;
            }
            if (i < bottom) {
                uis->skip_frame();             // hidden: not drawn this frame
                continue;
            }
            if (i < floor) {
                uis->let_go();                 // drawn, but no event reaches it
            }
            as_current(scene, "a UI's build", [uis] { uis->build(); });
        }
#else
        (void) bottom;
        (void) count;
#endif
    }

    void scenes_manager::render_with_uis(base_scene* scene) {
#if NEUTRINO_WITH_UI
        if (detail::scene_uis* const uis = detail::scene_context_access::uis_of(scene)) {
            // WITH_UI in render() adds to the frames built; to_nk_image(layer_id) reads them.
            const detail::scene_uis::current_scope current(*uis);
            scene->render();
            uis->finish();                     // on the UIs' layers, before they are combined
            return;
        }
#endif
        scene->render();
    }

    const detail::ui_state* scenes_manager::typing_ui() const {
#if NEUTRINO_WITH_UI
        if (m_stack.empty()) {
            return nullptr;
        }
        const size_t floor = input_floor();
        for (size_t i = m_stack.size(); i-- > floor;) {
            if (const detail::scene_uis* const uis = detail::scene_context_access::uis_of(m_stack[i].get())) {
                if (const detail::ui_state* const typing = uis->typing()) {
                    return typing;
                }
            }
        }
#endif
        return nullptr;
    }

    void scenes_manager::update_text_input() {
#if NEUTRINO_WITH_UI
        const detail::ui_state* const typing = typing_ui();
        if (typing == nullptr) {
            m_text_input.reset();              // stops what it started
            m_text_area.reset();
            return;
        }
        const std::optional <rect> area = typing->text_area();
        const bool started = !m_text_input;
        if (started) {
            m_text_input.emplace(get_window(), std::nullopt);
        }
        if (started || area != m_text_area) {
            if (area) {
                m_text_input->set_input_area(*area);
            } else {
                m_text_input->set_input_area(std::nullopt);
            }
            m_text_area = area;
        }
#endif
    }

    bool scenes_manager::empty() const {
        return m_stack.empty();
    }

    void push_scene(std::unique_ptr <base_scene> scene) {
        scenes_manager::push_scene(std::move(scene));
    }

    void push_scene(std::unique_ptr <base_scene> scene, transition t) {
        ENFORCE(static_cast <bool>(t), "push_scene: the transition holds none (moved from?)");
        scenes_manager::push_scene(std::move(scene), std::move(t));
    }

    void pop_scene() {
        scenes_manager::pop_scene();
    }

    void pop_scene(transition t) {
        ENFORCE(static_cast <bool>(t), "pop_scene: the transition holds none (moved from?)");
        scenes_manager::pop_scene(std::move(t));
    }

    void replace_scene(std::unique_ptr <base_scene> scene) {
        scenes_manager::replace_scene(std::move(scene));
    }

    void replace_scene(std::unique_ptr <base_scene> scene, transition t) {
        ENFORCE(static_cast <bool>(t), "replace_scene: the transition holds none (moved from?)");
        scenes_manager::replace_scene(std::move(scene), std::move(t));
    }

    void pin_scene(std::unique_ptr <base_scene> scene) {
        scenes_manager::pin_scene(std::move(scene));
    }

    void unpin_scene() {
        scenes_manager::unpin_scene();
    }
}
