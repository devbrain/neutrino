#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <neutrino/application.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/scene/scene_stack.hh>
#include <sdlpp/core/app_metadata.hh>
#include <sdlpp/core/error.hh>
#include <sdlpp/input/mouse.hh>
#include <sdlpp/video/display.hh>
#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>
#include <failsafe/logger/backend/sdl_backend.hh>

#include "audio/sound_system.hh"
#include "input/modifier_match.hh"
#include "input/gamepads.hh"
#include "input/mouse_pointer_state.hh"
#include "scene/scenes_manager.hh"
#include "services/service_locator.hh"
#include "video/world/sprites_manager.hh"
#include "video/atlas/texture_registry.hh"
#include "video/text/fonts_manager.hh"
#include "video/sprite/sprite_registry.hh"
#include "video/fullscreen.hh"
#include "video/painter/painter_state_stack.hh"
#include "video/texture/target_geometry.hh"
#include "video/texture/texture_allocator.hh"
#include "video/texture/texture_record.hh"
#include "services/application_scoped.hh"
#include "services/service_access.hh"
#include "user_storage_state.hh"
#include "application_internals.hh"

#include <neutrino/video/device.hh>
#include <neutrino/video/world/resource_cache.hh>

#include "events/detail/events.hh"

namespace neutrino {
    namespace {
        [[nodiscard]] sdlpp::logical_presentation to_sdl(scale_mode mode) noexcept {
            switch (mode) {
                case scale_mode::letterbox: return sdlpp::logical_presentation::letterbox;
                case scale_mode::integer_scale: return sdlpp::logical_presentation::integer_scale;
                case scale_mode::overscan: return sdlpp::logical_presentation::overscan;
                case scale_mode::stretch: return sdlpp::logical_presentation::stretch;
            }
            return sdlpp::logical_presentation::letterbox;
        }

        // The end of a frame drawn at @p now window pixels; @p last is the previous frame's.
        // The pooled textures of an old size would be reused only if the window came back to
        // exactly that size. They are dropped after the first frame at the
        // new size, so the textures given back during it go too: those of a scene popped or
        // hidden before it was drawn at the new size. Pooled textures of other sizes stay.
        void drop_old_window_size(dim& last, dim now) {
            const dim previous = std::exchange(last, now);
            if (previous == now || previous.empty()) {
                return;
            }
            if (auto* allocator = maybe_texture_allocator()) {
                allocator->drop_pooled(previous);
            }
        }

        // The toggles made since the last cycle: one switch if
        // they did not cancel out. A refused switch is logged, and the next toggle flips the
        // state the window is still in.
        void apply_fullscreen_toggles(sdlpp::window& window) {
            auto& tracker = detail::fullscreen();
            const auto target = tracker.take();
            if (!target) {
                return;
            }
            const auto mode = *target ? sdlpp::fullscreen_mode::fullscreen : sdlpp::fullscreen_mode::windowed;
            if (const auto switched = window.set_fullscreen(mode)) {
                tracker.track(*target);
            } else {
                LOG_ERROR("Failed to switch to", *target ? "fullscreen:" : "windowed:", switched.error());
                tracker.track(window.is_fullscreen());
            }
        }

        // Runs one restorer (texture::on_lost) with a painter state of its own, the defaults:
        // a reset is handled outside every scene, and painter calls need one
        // current. What the restorer sets stays with it, so neither the next restorer nor
        // a scene current around the reset sees it; a push it leaves is undone and fails, which
        // loses its texture.
        void run_restorer(const std::function <void()>& restore) {
            detail::painter_state_stack defaults;
            detail::painter_state_stack::current_scope current(defaults);
            restore();
            current.finish("a restorer (texture::on_lost)");
        }

        // A render reset or a lost device: the textures restored, or a throw,
        // which ends the application, when the policy forbids it, the device is gone or a texture
        // could not be restored.
        void restore_textures(sdlpp::event_type reset, texture_loss_policy policy, texture_registry& atlases) {
            // What a render reset cannot restore ends the application: the
            // throw leaves through sdlpp's event entry point as SDL_APP_FAILURE, and SDL shuts the
            // application down in order (on_quit(), teardown(), destructors).
            if (reset == sdlpp::event_type::render_device_lost) {
                throw std::runtime_error("the render device was lost (SDL_EVENT_RENDER_DEVICE_LOST)");
            }
            const bool device = reset == sdlpp::event_type::render_device_reset;
            const char* event_name = device ? "SDL_EVENT_RENDER_DEVICE_RESET" : "SDL_EVENT_RENDER_TARGETS_RESET";
            if (policy == texture_loss_policy::abend) {
                throw std::runtime_error(std::string("a render reset (") + event_name
                                         + ") under texture_loss_policy::abend");
            }
            // The allocator's layer targets and scene canvases first: cleared and marked for redraw.
            if (auto* allocator = maybe_texture_allocator()) {
                if (device) {
                    allocator->on_device_reset();
                } else {
                    allocator->on_targets_reset();
                }
            }
            // Then every other texture, refilled by what its owner gave: the atlases before the
            // textures whose restorers may draw from them.
            std::vector <std::string> lost;
            if (device) {
                atlases.restore(get_renderer(), lost);
                detail::texture_internal::recreate(run_restorer, lost);
            } else {
                detail::texture_internal::restore_targets(run_restorer, lost);
            }
            if (!lost.empty()) {
                std::string message = std::string("a render reset (") + event_name + ") lost "
                                      + std::to_string(lost.size()) + (lost.size() == 1 ? " texture:" : " textures:");
                for (const auto& one : lost) {
                    message += "\n  " + one;
                }
                throw std::runtime_error(message);
            }
        }
    }

    struct application::impl {
        application_config m_cfg;

        // The audio device belongs to an SDL session, as the window and renderer do: opened in
        // on_ready(), closed at the end of on_quit(), before SDL quits. Made with the
        // application instead, it outlived the SDL_Quit that closed its device, and an
        // application run again in the same process (NEUTRINO_MAIN's, once per SDL_AppInit)
        // had no sound: its first sound failed, or played into a stream SDL had closed.
        std::optional <sound_system> m_sound_system;
        gamepads m_gamepads;
        scenes_manager m_scenes_manager;
        texture_registry m_textures;
        sprites_manager m_sprites;
        // The shared tileset render-resource cache. Held by pointer and
        // torn down explicitly in on_quit() (~application as a fallback) while m_textures/m_sprites are still
        // published, since destroy_bundle unregisters through the service_locator.
        std::unique_ptr <resource_cache> m_resource_cache;
        std::unique_ptr <fonts_manager> m_fonts_manager;
        sprite_registry m_sprite_registry;
        // This application opened the application scope (on_ready) and has not closed it.
        bool m_scope_open = false;
        // Last render_size() delivered via on_resize, so a window_pixel_size_changed
        // that leaves the render space unchanged (e.g. a logical-mode resize) does
        // not spuriously re-fire the hook.
        dim m_last_render_size{0, 0};
        // The window's pixel size in the last frame: what the scene canvases and the layers without
        // a size of their own take. A frame at another size drops the pooled textures of
        // this one. Zero before the first frame.
        dim m_last_frame_pixels{0, 0};
        // Fixed-step accumulator: unconsumed real time (seconds) carried between frames.
        // on_update adds the clamped frame delta and drains it in whole `fixed.period` ticks.
        float m_accum = 0.0f;
        // Set once on_ready() has published the services, before the subclass's ready() hook
        // runs. SDL calls on_quit() even when startup failed before on_ready (a
        // renderer that could not be created, say), and application::teardown() promises the
        // subclass a live renderer/audio and a ready() that has run. Without this marker that
        // promise is broken exactly when it matters, turning a recoverable startup failure into
        // a crash inside the subclass's own cleanup.
        bool m_services_published = false;
        // The program's arguments after its name (arguments()), kept by on_config().
        std::vector <std::string> m_arguments;
        // Once per frame, after the global actions and before the fixed steps: the simplex
        // adapter's (application_internals).
        detail::application_internals::frame_hook m_frame_hook;

        explicit impl(const application_config& cfg)
            : m_cfg(cfg) {
        }
    };

    application::application()
        : application(application_config{}) {
    }

    application::application(const application_config& cfg)
        : m_pimpl(std::make_unique <impl>(cfg)) {
        auto& services = service_locator::instance();
        ENFORCE(!services.get_application(), "neutrino::application was already initialized");

        // Validate the scheduler ONCE, here, rather than per frame: every one of these silently
        // breaks the simulation in a way that is hard to trace back to the config.
        //   period <= 0    -> `accum >= period` is always true, so the loop runs the full substep
        //                     cap every frame handing physics a zero (or negative!) dt;
        //   max_substeps<=0-> the loop body never runs, so the simulation never advances at all;
        //   max_frame <= 0 -> nothing is ever added to the accumulator, likewise never advancing.
        // Non-finite values are rejected too: a NaN period makes every comparison false, which
        // presents as a silently frozen game.
        const fixed_step_config& fx = m_pimpl->m_cfg.fixed;
        ENFORCE(std::isfinite(fx.period.count()) && fx.period.count() > 0.0f,
                "application_config.fixed.period must be finite and > 0 (got ", fx.period.count(), ")");
        ENFORCE(fx.max_substeps > 0,
                "application_config.fixed.max_substeps must be > 0 (got ", fx.max_substeps, ")");
        // Only positivity is required. A clamp SMALLER than the period is legitimate -- e.g. a
        // 120 Hz render cadence driving a 60 Hz simulation -- because the accumulator carries
        // across frames: successive clamped deltas still add up to a step. Only a non-positive
        // clamp truly starves it.
        ENFORCE(std::isfinite(fx.max_frame.count()) && fx.max_frame.count() > 0.0f,
                "application_config.fixed.max_frame must be finite and > 0 (got ", fx.max_frame.count(), ")");
        detail::check_user_storage_names(m_pimpl->m_cfg.organization, m_pimpl->m_cfg.application_name);
    }

    application::~application() {
        // Normally on_quit() already closed the application scope and reset the cache while
        // the render services were live; these are idempotent fallbacks for an abnormal
        // teardown path.
        if (m_pimpl->m_scope_open) {
            m_pimpl->m_scope_open = false;
            scenes_manager::release_actions();
            detail::close_application_scope();
        }
        detail::close_user_storage();
        m_pimpl->m_resource_cache.reset();
        service_locator::instance().clear_application(*this);
    }

    sdlpp::window_config application::get_window_config() {
        if (m_pimpl->m_cfg.width <= 0 || m_pimpl->m_cfg.height <= 0) {
            if (auto d = sdlpp::display_manager::get_primary_display()) {
                if (auto mode = d->get_desktop_mode()) {
                    if (m_pimpl->m_cfg.width <= 0) {
                        m_pimpl->m_cfg.width = static_cast <int>(mode->width);
                    }
                    if (m_pimpl->m_cfg.height <= 0) {
                        m_pimpl->m_cfg.height = static_cast <int>(mode->height);
                    }
                }
            }
            // Fallbacks if query fails
            if (m_pimpl->m_cfg.width <= 0) m_pimpl->m_cfg.width = 1280;
            if (m_pimpl->m_cfg.height <= 0) m_pimpl->m_cfg.height = 720;
        }

        auto flags = m_pimpl->m_cfg.flags;
        if (m_pimpl->m_cfg.fullscreen) {
            flags = flags | sdlpp::window_flags::fullscreen;
        }
        if (m_pimpl->m_cfg.high_pixel_density) {
            flags = flags | sdlpp::window_flags::high_pixel_density;
        }

        return {
            m_pimpl->m_cfg.title,
            m_pimpl->m_cfg.width,
            m_pimpl->m_cfg.height,
            flags,
            m_pimpl->m_cfg.target_fps
        };
    }

    void application::on_config(int argc, char* argv[]) {
        // The names, as the application's metadata. SDL keeps it as global properties, which
        // SDL_Quit forgets, so every start sets it; this runs after SDL_Init and before the
        // window is made, which is when Wayland and X11 read it.
        const auto tell = [](sdlpp::app_metadata_property p, const std::string& value) {
            if (value.empty()) {
                return;
            }
            if (const auto set = sdlpp::set_app_metadata_property(p, value); !set) {
                LOG_ERROR("application metadata:", set.error());
            }
        };
        tell(sdlpp::app_metadata_property::name, m_pimpl->m_cfg.application_name);
        tell(sdlpp::app_metadata_property::creator, m_pimpl->m_cfg.organization);

        // argv[0] names the program. A harness may start one with no arguments at all.
        m_pimpl->m_arguments.clear();
        if (argv == nullptr) {
            return;
        }
        for (int i = 1; i < argc; ++i) {
            m_pimpl->m_arguments.emplace_back(argv[i]);
        }
    }

    const std::vector <std::string>& application::arguments() const noexcept {
        return m_pimpl->m_arguments;
    }

    void application::on_ready() {
        game_application::on_ready();
        failsafe::logger::set_backend(failsafe::logger::backends::make_sdl_backend());

        service_locator::instance().set_application(*this);
        // Before anything makes a texture: from_image() and the texture registry read it.
        detail::set_texture_loss_policy(m_pimpl->m_cfg.texture_loss);
        // application_scoped objects may be made from here until on_quit() closes the scope.
        detail::open_application_scope();
        m_pimpl->m_scope_open = true;

        // Every engine event type, registered before any game code runs.
        scenes_manager::register_events();
        detail::fullscreen_event::init();
        detail::fullscreen().begin(get_window().is_fullscreen());

        service_locator::instance().set_renderer(get_renderer());
        // The game_application path leaves vsync off; honor the config so apps present
        // without tearing by default (fast full-screen scrolling otherwise tears).
        if (auto vs = get_renderer().set_vsync(m_pimpl->m_cfg.vsync); !vs) {
            LOG_ERROR("Failed to set vsync:", vs.error());
        }
        // Logical presentation (if a design resolution was configured) must be set
        // before scenes enter, so their first on_resize sees the render coordinate
        // space, not the raw drawable size.
        if (m_pimpl->m_cfg.logical_size) {
            const auto ls = *m_pimpl->m_cfg.logical_size;
            if (const auto lp = get_renderer().set_logical_presentation(
                ls.width, ls.height, to_sdl(m_pimpl->m_cfg.scale)); !lp) {
                LOG_ERROR("Failed to set logical presentation:", lp.error());
            }
        }
        set_pixel_snap(m_pimpl->m_cfg.snap);
        m_pimpl->m_last_render_size = render_size();
        // A run owes its scenes no time left from a run before it in the same process
        // (NEUTRINO_MAIN's application runs once per SDL_AppInit).
        m_pimpl->m_accum = 0.0f;
        service_locator::instance().set_window(get_window());
        service_locator::instance().set_gamepads(m_pimpl->m_gamepads);
        service_locator::instance().set_sound_system(m_pimpl->m_sound_system.emplace());
        service_locator::instance().set_scenes_manager(m_pimpl->m_scenes_manager);
        service_locator::instance().set_texture_registry(m_pimpl->m_textures);
        service_locator::instance().set_sprites_manager(m_pimpl->m_sprites);
        m_pimpl->m_resource_cache = std::make_unique <resource_cache>();
        service_locator::instance().set_resource_cache(*m_pimpl->m_resource_cache);
        m_pimpl->m_fonts_manager = std::make_unique <fonts_manager>();
        service_locator::instance().set_fonts_manager(*m_pimpl->m_fonts_manager);
        service_locator::instance().set_sprite_registry(m_pimpl->m_sprite_registry);
        // The texture allocator is application_scoped. Made here, early, so it is
        // destroyed after anything made later that may hold its handles.
        (void) require_texture_allocator();

        // sdlpp initializes SDL with video|events only; without the gamepad
        // subsystem SDL emits no gamepad events at all. Optional: a failure is
        // logged, not fatal. Ref-counted, and SDL_Quit at teardown releases it.
        if (!init_subsystem(sdlpp::init_flags::gamepad)) {
            LOG_ERROR("Failed to initialize gamepad subsystem:", sdlpp::get_error());
        }
        // Everything teardown() promises is now true. Marked BEFORE ready() rather than after, so
        // a ready() that allocates and then throws still gets its release hook -- the services it
        // allocated against are up either way.
        m_pimpl->m_services_published = true;
        scenes_manager::setup_actions();
        // ready() may read the player's settings
        detail::open_user_storage(m_pimpl->m_cfg.organization, m_pimpl->m_cfg.application_name);
        ready();
        if (auto scene = create_initial_scene()) {
            m_pimpl->m_scenes_manager.push_scene_sync(std::move(scene));
        } else {
            THROW_RUNTIME("Failed to create initial scene");
        }
    }

    void application::on_update(float dt) {
        // Fire any audio finish/loop callbacks (relayed from the audio thread) on the main
        // thread, before this frame's simulation so a callback can affect it same-frame.
        m_pimpl->m_sound_system->dispatch_callbacks();

        m_pimpl->m_sprites.update(sprite_animation_duration{dt * 1000.0f});

        // Capture input before a scene changes render targets, so the pointer uses the
        // window's presentation mapping.
        const input_snapshot input = sample_input();
        update_scene(dt, input);
    }

    void application::update_scene(float dt, const input_snapshot& sampled) {
        if (!m_pimpl->m_scenes_manager.empty()) {
            // Global actions fire once per frame, before the fixed steps: a frame that runs no
            // step does not lose their press. Each takes the press it fires on from the
            // snapshot the scenes get.
            const auto taken = m_pimpl->m_scenes_manager.fire_global_actions(sampled);
            const input_snapshot& input = taken ? *taken : sampled;
            // The frame hook (simplex's on_update) runs once per frame with the elapsed time as
            // it is, after the global actions took their presses and before the fixed steps.
            // It never throws.
            if (m_pimpl->m_frame_hook) {
                m_pimpl->m_frame_hook(dt, input);
            }
            // Fixed-step scheduler: the sim advances in constant `period` ticks decoupled from the
            // display rate. Clamp the frame delta (a stall must not spiral) into the accumulator, then
            // run whole ticks -- up to max_substeps -- with a constant dt. Input was sampled
            // once for the frame; only the first substep receives its edges.
            const fixed_step_config& fx = m_pimpl->m_cfg.fixed;
            const float period = fx.period.count();
            // Edges belong to ONE substep. A 120 Hz sim on a 60 Hz display runs 2 substeps per
            // frame, so passing all edges to both would fire every one-shot action twice per click.
            // The first substep sees the transitions, the rest see held-only. A frame that runs no
            // substep (a display faster than the sim) keeps its edges for the next one that runs.
            const input_snapshot held_only = input.without_edges();
            m_pimpl->m_accum += std::min(dt, fx.max_frame.count());
            // A scene that throws ends the application: the exception leaves through sdlpp's
            // iterate entry point as SDL_APP_FAILURE, and SDL shuts the application down in order
            // (on_quit(): every scene's on_exit, then teardown()). Logged here with what threw.
            try {
                int step = 0;
                for (; m_pimpl->m_accum >= period && step < fx.max_substeps; ++step) {
                    m_pimpl->m_scenes_manager.fixed_update(sim_duration{period},
                                                           step == 0 ? input : held_only);
                    m_pimpl->m_accum -= period;
                }
                if (step == 0) {
                    m_pimpl->m_scenes_manager.keep_edges(input);
                }
                // Hit the substep cap with time still owed: the machine cannot keep up. DROP the
                // backlog instead of carrying it -- otherwise, at any frame rate below
                // 1 / (max_substeps * period) (24 FPS with the defaults), the debt grows every frame and
                // simulation plus input fall ever further behind, which is precisely the
                // spiral-of-death the cap exists to prevent. The game runs in slow motion for the
                // stall rather than accumulating an unpayable debt.
                if (step == fx.max_substeps && m_pimpl->m_accum >= period) {
                    m_pimpl->m_accum = 0.0f;
                }
            } catch (const std::exception& ex) {
                LOG_ERROR("Scene update threw:", ex.what());
                throw;
            } catch (...) {
                LOG_ERROR("Scene update threw an unknown exception");
                throw;
            }
        } else {
            quit();
            return;
        }
    }

    input_snapshot application::sample_input() {
        // Position comes from SDL directly, NOT from the event-tracked position: the latter starts
        // at {0,0} and stays there until the first mouse event, so the opening frames would report
        // the top-left corner as a real pointer position (a scene steering from it would snap to
        // the origin before the player ever moved the mouse). The mouse state answers the live
        // position from frame one; mouse FOCUS says whether that position means anything at all.
        const auto mouse = sdlpp::get_mouse_state_f();
        const window_pos window{mouse.x, mouse.y};
        const pointer_state pointer{
            window, to_render_coords(window),
            sdlpp::get_mouse_focus() != nullptr
        };
        // Buttons still come from the tracked state -- it carries the per-frame edges, which a
        // stateless SDL query cannot.
        const auto conv = [](sdlpp::button_state b) {
            return button_state{b.pressed, b.released, b.held};
        };

        input_snapshot snap;
        snap.set_pointer(pointer);
        snap.set_mouse(sdlpp::mouse_button::left, conv(get_mouse(sdlpp::mouse_button::left)));
        snap.set_mouse(sdlpp::mouse_button::middle, conv(get_mouse(sdlpp::mouse_button::middle)));
        snap.set_mouse(sdlpp::mouse_button::right, conv(get_mouse(sdlpp::mouse_button::right)));
        snap.set_mouse(sdlpp::mouse_button::x1, conv(get_mouse(sdlpp::mouse_button::x1)));
        snap.set_mouse(sdlpp::mouse_button::x2, conv(get_mouse(sdlpp::mouse_button::x2)));
        snap.set_wheel(get_mouse_wheel());

        // Keyboard
        snap.set_modifiers(input_detail::current_modifiers());
        for (std::size_t i = 0; i < input_snapshot::max_scancodes; ++i) {
            const auto scan = static_cast <sdlpp::scancode>(i);
            const auto state = get_key(scan);
            if (state.held || state.pressed || state.released) {
                snap.set_key(scan, conv(state));
            }
        }

        // Gamepads
        for (int slot = 0; slot < static_cast <int>(input_snapshot::max_gamepad_slots); ++slot) {
            if (!m_pimpl->m_gamepads.is_gamepad_connected(slot)) {
                continue;
            }
            snap.set_gamepad_connected(slot, true);
            for (std::size_t b = 0; b < input_snapshot::max_gamepad_buttons; ++b) {
                const auto btn = static_cast <sdlpp::gamepad_button>(b);
                const auto bs = m_pimpl->m_gamepads.get_gamepad_button_state(slot, btn);
                if (bs.held || bs.pressed || bs.released) {
                    snap.set_gamepad_button(slot, btn, conv(bs));
                }
            }
            for (std::size_t a = 0; a < input_snapshot::max_gamepad_axes; ++a) {
                const auto axis = static_cast <sdlpp::gamepad_axis>(a);
                const float val = m_pimpl->m_gamepads.get_gamepad_axis(slot, axis);
                if (val != 0.0f) {
                    snap.set_gamepad_axis(slot, axis, val);
                }
            }
        }

        return snap;
    }

    void application::on_render(renderer& r) {
        // A trim requested since the last frame (low memory) runs here, on the main thread.
        if (auto* allocator = maybe_texture_allocator()) {
            allocator->begin_frame();
        }
        // The sizes scaled text no longer uses are dropped here.
        if (auto* fonts = maybe_fonts_manager()) {
            fonts->begin_frame();
        }
        // Read while the window is bound: the size the scene canvases and layers mirror this frame.
        const dim window_pixels = detail::bound_target_geometry().size;
        r.set_draw_color(sdlpp::colors::black);
        // The scene manager clears the window itself, unless a full-screen scene canvas covers it.
        render_scene();
        r.present();
        drop_old_window_size(m_pimpl->m_last_frame_pixels, window_pixels);

        // End of frame: clear transient gamepad state (pressed/released) at
        // the same point where sdlpp clears keyboard/mouse transients.
        // Events for the next frame arrive after this, so a press stays
        // visible to scene updates for exactly one full frame. Clearing at
        // the start of on_update would wipe presses delivered just before
        // the iterate and they would never be observable.
        m_pimpl->m_gamepads.clear_state();
    }

    void application::render_scene() {
        // A scene that throws ends the application; logged here with what threw.
        try {
            m_pimpl->m_scenes_manager.render();
        } catch (const std::exception& ex) {
            LOG_ERROR("Scene render threw:", ex.what());
            throw;
        } catch (...) {
            LOG_ERROR("Scene render threw an unknown exception");
            throw;
        }
    }

    void application::handle_event(const neutrino::event& e) {
        // Engine-internal and applied here, before event(), which an application may override.
        if (sdlpp::event_registry::is_custom(e.type())
            && static_cast <std::uint32_t>(e.type()) == detail::fullscreen_event::category()) {
            apply_fullscreen_toggles(get_window());
            return;
        }
        // The window entered or left fullscreen: a switch sent, or one made by something else,
        // which the next toggle then flips.
        if (e.type() == sdlpp::event_type::window_enter_fullscreen) {
            detail::fullscreen().track(true);
        } else if (e.type() == sdlpp::event_type::window_leave_fullscreen) {
            detail::fullscreen().track(false);
        }
        if (auto change = m_pimpl->m_gamepads.handle_event(e)) {
            if (change->connected) {
                on_gamepad_connected(change->index);
            } else {
                on_gamepad_disconnected(change->index);
            }
        }
        if (e.type() == sdlpp::event_type::render_targets_reset
            || e.type() == sdlpp::event_type::render_device_reset
            || e.type() == sdlpp::event_type::render_device_lost) {
            restore_textures(e.type(), m_pimpl->m_cfg.texture_loss, m_pimpl->m_textures);
        }
        // The drawable changed (resize, fullscreen toggle, HiDPI move). Recompute
        // the render space and, if it actually changed, deliver it to the resize hook.
        // In logical mode the render space is fixed, so this dedups to nothing.
        if (e.type() == sdlpp::event_type::window_pixel_size_changed) {
            if (const dim now = render_size(); now.width != m_pimpl->m_last_render_size.width
                                               || now.height != m_pimpl->m_last_render_size.height) {
                m_pimpl->m_last_render_size = now;
                resize_scene(now);
            }
        }
        // The pointer is scaled by the window coordinates one render pixel spans
        // (input/mouse_pointer.hh), which a resize or a fullscreen switch may change.
        if (e.type() == sdlpp::event_type::window_resized
            || e.type() == sdlpp::event_type::window_pixel_size_changed) {
            if (auto* pointer = detail::maybe_mouse_pointer()) {
                pointer->refresh();
            }
        }
        event(e);
    }

    void application::toggle_fullscreen() {
        neutrino::toggle_fullscreen();
    }

    void application::event(const neutrino::event& e) {
        // A scene that throws -- in handle_event, or in a scene change applied here (on_enter,
        // on_exit, on_pause, on_resume, on_resize) -- ends the application: the exception
        // leaves through sdlpp's event entry point as SDL_APP_FAILURE. Logged here.
        try {
            m_pimpl->m_scenes_manager.handle_event(e);
        } catch (const std::exception& ex) {
            LOG_ERROR("Scene event handler threw:", ex.what());
            throw;
        } catch (...) {
            LOG_ERROR("Scene event handler threw an unknown exception");
            throw;
        }
    }

    void application::resize_scene(dim size) {
        // A scene that throws ends the application; logged here.
        try {
            m_pimpl->m_scenes_manager.notify_resize(size);
        } catch (const std::exception& ex) {
            LOG_ERROR("Scene resize handler threw:", ex.what());
            throw;
        } catch (...) {
            LOG_ERROR("Scene resize handler threw an unknown exception");
            throw;
        }
    }

    void application::on_low_memory() {
        // SDL may deliver this from any thread, even while on_quit() is
        // destroying the texture allocator, and textures may only be destroyed on the main
        // thread. So only set the trim flag, which lives outside the allocator: nothing here
        // touches an object that may be going away. The next begin_frame() runs the trim.
        detail::texture_allocator::request_trim();
    }

    void application::on_quit_requested() {
        if (on_close_requested()) {
            quit();
        }
    }

    void application::on_quit() noexcept {
        // Tear down the scene stack while the renderer, window and audio are
        // still alive — scenes may release textures / sounds in on_exit().
        try {
            m_pimpl->m_scenes_manager.finish();
        } catch (...) {
            LOG_ERROR("Scene teardown threw during shutdown");
        }
        // Then the subclass's own resources, for the same reason and in the same window: the scene
        // stack above is now drained (finish() guards each on_exit individually, so one failure
        // cannot leave a scene holding what we are about to release), and the renderer/audio those
        // resources unregister through are alive. Members released here instead of in the subclass
        // destructor, which under NEUTRINO_MAIN runs long after the renderer is gone: right after
        // on_quit(), sdlpp releases the window and the renderer (game_application::on_sdl_shutdown())
        // and quits SDL.
        //
        // Skipped entirely if startup never reached on_ready: SDL still calls on_quit() after a
        // failed renderer/window creation, and teardown() documents that ready() has run and the
        // services are live. Calling it anyway would have a subclass release state it never
        // built.
        if (m_pimpl->m_services_published) {
            try {
                teardown();
            } catch (const std::exception& e) {
                LOG_ERROR("application::teardown threw during shutdown:", e.what());
            } catch (...) {
                LOG_ERROR("application::teardown threw during shutdown");
            }
        }
        // After teardown(), which may save: closing commits (a failure is logged)
        detail::close_user_storage();
        // The application-scoped objects go next, newest first, while SDL is still up: the
        // texture allocator (made early in on_ready()). The painter state went with the scenes.
        // The handles the scenes held are already back. They may use the services below, never
        // the reverse.
        if (m_pimpl->m_scope_open) {
            m_pimpl->m_scope_open = false;
            // The actions still alive keep their records: the table goes with the scope.
            scenes_manager::release_actions();
            detail::close_application_scope();
        }
        // Now that scenes (and their world_renderers) have released their handles,
        // tear the cache down while the renderer, texture registry and sprite
        // manager are still alive — destroy_bundle destroys GPU textures and
        // unregisters through the still-published services.
        m_pimpl->m_resource_cache.reset();
        // Toggles not applied yet are dropped; a toggle from now on is an ENFORCE.
        detail::fullscreen().end();
        detail::fullscreen_event::drain();
        game_application::on_quit();
        detail::set_texture_loss_policy(texture_loss_policy::producers);
        service_locator::instance().clear_application(*this);
        // Last, after everything above that may play through it, and before SDL quits.
        m_pimpl->m_sound_system.reset();
    }

    void detail::application_internals::set_frame_hook(application& app, frame_hook hook) {
        app.m_pimpl->m_frame_hook = std::move(hook);
    }

    float detail::application_internals::frame_rate(const application& app) noexcept {
        return app.fps();
    }

    bool detail::application_internals::has_focus(const application& app) noexcept {
        return app.is_focused();
    }
}
