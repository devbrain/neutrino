//
// Created by igor on 18/10/2026.
//

#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <sdlpp/core/log.hh>
#include <neutrino/simplex/application.hh>
#include <neutrino/video/device.hh>

#include "application_internals.hh"
#include "simplex/detail/application_adapter.hh"
#include "simplex/detail/simplex_scene.hh"
#include "video/painter/painter_context.hh"

namespace neutrino::simplex::detail {
    namespace {
        application_config make_config(const startup_settings& settings) {
            const int width_px = settings.canvas_size.width;
            const int height_px = settings.canvas_size.height;
            const float scale = settings.scale;
            if (width_px <= 0 || height_px <= 0 || !std::isfinite(scale) || scale <= 0.0f) {
                throw std::invalid_argument("Simplex dimensions and scale must be positive; scale must be finite");
            }
            // Do not round the input dimensions through float: INT_MAX rounds
            // up to an unrepresentable int even at scale 1. Check before casting.
            const double width = static_cast<double>(width_px) * static_cast<double>(scale);
            const double height = static_cast<double>(height_px) * static_cast<double>(scale);
            constexpr auto maximum = static_cast<double>(std::numeric_limits<int>::max());
            if (width < 1.0 || height < 1.0 || width > maximum || height > maximum) {
                throw std::invalid_argument("Simplex scaled window dimensions must fit positive int values");
            }

            application_config cfg;
            cfg.title = settings.title;
            cfg.width = static_cast<int>(width);
            cfg.height = static_cast<int>(height);
            cfg.logical_size = neutrino::dim{width_px, height_px};
            cfg.scale = scale_mode::integer_scale;
            cfg.fullscreen = settings.fullscreen;
            cfg.vsync = settings.vsync ? 1 : 0;
            return cfg;
        }

        void log_cleanup_error(const char* message) noexcept {
            try {
                SDLPP_LOG_APP_ERROR("Simplex on_destroy failed: ", message);
            } catch (...) {
                // Cleanup must complete even if formatting the diagnostic fails.
            }
        }

        // What a call of the engine's drawing from a simplex program's callbacks fails with.
        constexpr const char* engine_drawing_refused =
            "a simplex program draws on its screen: call the application's drawing (draw_point, draw_line, "
            "draw_text, ...), not the engine's";
    }

    application_adapter::application_adapter(simplex::application* owner, const startup_settings& settings)
        : application(make_config(settings)),
          m_owner(owner),
          m_screen_settings{.size = settings.canvas_size, .true_color = settings.true_color,
                            .palette = settings.palette} {
        neutrino::detail::application_internals::set_frame_hook(
            *this, [this](float dt, const input_snapshot& input) { run_update(dt, input); });
    }

    void application_adapter::ready() {
        m_screen.emplace(get_renderer(), m_screen_settings);
        // The scene the user's callbacks run beside: on_create here, on_update in run_update().
        m_scene = std::make_unique <simplex_scene>(*this);

        try {
            m_state = lifecycle::creating;
            {
                neutrino::detail::no_scene_reason_scope refused(engine_drawing_refused);
                if (!m_owner->on_create()) {
                    throw std::runtime_error("Simplex on_create returned false");
                }
            }
            m_state = lifecycle::running;
        } catch (...) {
            stop();
            throw; // The entry point reports initialization failure, then calls teardown.
        }
    }

    std::unique_ptr<base_scene> application_adapter::create_initial_scene() {
        return std::move(m_scene);
    }

    detail::screen* application_adapter::screen() noexcept {
        return m_screen ? &*m_screen : nullptr;
    }

    bool application_adapter::on_close_requested() {
        // Only while the program runs: SDL++ hands no event on once the application stopped,
        // and none arrives before on_create has finished.
        try {
            neutrino::detail::no_scene_reason_scope refused(engine_drawing_refused);
            return m_owner->on_close_requested();
        } catch (...) {
            fail(std::current_exception());
            return true;
        }
    }

    void application_adapter::run_update(float dt, const input_snapshot& input) noexcept {
        // No callback runs after the application stopped (on_update returned false or threw),
        // nor before on_create succeeded.
        if (m_state != lifecycle::running || !is_running() || m_running_scene == nullptr) return;
        try {
            // The screen persists between frames (simplex::application::on_update promises it):
            // no clear here; on_update clears when it wants a fresh frame.
            bool keep_running = false;
            {
                neutrino::detail::no_scene_reason_scope refused(engine_drawing_refused);
                keep_running = m_owner->on_update(dt, input);
            }
            if (!keep_running) stop();
        } catch (...) {
            fail(std::current_exception());
        }
    }

    void application_adapter::scene_entered(base_scene* scene) noexcept {
        m_running_scene = scene;
    }

    void application_adapter::scene_exited() noexcept {
        m_running_scene = nullptr;
    }

    void application_adapter::present() noexcept {
        if (m_state != lifecycle::running || !is_running()) return;
        // Presenting the screen is the whole frame: a rejected upload or copy stops the app (the
        // entry point reports it) rather than being logged and skipped like an ordinary draw.
        try {
            m_screen->present(get_renderer());
        } catch (...) {
            fail(std::current_exception());
        }
    }

    void application_adapter::event(const neutrino::event& e) {
        neutrino::application::event(e);
        if (e.type() == sdlpp::event_type::render_device_reset && m_screen) {
            m_screen->device_reset();
        }
    }

    void application_adapter::stop() noexcept {
        if (m_state == lifecycle::creating || m_state == lifecycle::running) {
            m_state = lifecycle::stopped;
        }
        quit();
    }

    void application_adapter::fail(std::exception_ptr error) noexcept {
        stop();
        if (!m_failure) m_failure = std::move(error);
    }

    void application_adapter::rethrow_failure() {
        if (m_failure) {
            std::rethrow_exception(std::exchange(m_failure, nullptr));
        }
    }

    void application_adapter::teardown() {
        if (m_state == lifecycle::destroyed) return;
        const bool entered_create = m_state != lifecycle::idle;
        // Stop and mark cleanup before invoking user code. Even a throwing or
        // reentrant cleanup must not allow further callbacks or invoke this hook twice.
        m_state = lifecycle::destroyed;
        quit();
        if (entered_create) {
            try {
                neutrino::detail::no_scene_reason_scope refused(engine_drawing_refused);
                m_owner->on_destroy();
            } catch (const std::exception& error) {
                log_cleanup_error(error.what());
            } catch (...) {
                log_cleanup_error("unknown exception");
            }
        }
        m_scene.reset();                          // a ready() that failed after making it
        m_screen.reset();
    }
}
