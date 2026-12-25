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
#include "scene/scene_context_access.hh"
#include "video/painter/painter_state_stack.hh"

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

        template <typename T>
        T checked(sdlpp::expected<T, std::string> result) {
            if (!result) throw std::runtime_error(result.error());
            if constexpr (!std::is_void_v<T>) return std::move(*result);
        }

        void log_cleanup_error(const char* message) noexcept {
            try {
                SDLPP_LOG_APP_ERROR("Simplex on_destroy failed: ", message);
            } catch (...) {
                // Cleanup must complete even if formatting the diagnostic fails.
            }
        }

        // Keep callback drawing in the persistent canvas, restoring the previous
        // target even when a callback throws or uses nested render targets. The draw colour
        // the callbacks set is the simplex scene's painter state, which persists by itself.
        class canvas_scope {
            public:
                explicit canvas_scope(neutrino::texture& canvas)
                    : m_target(canvas.bind()) {
                }

                void restore() {
                    m_target.end();
                }

                canvas_scope(const canvas_scope&) = delete;
                canvas_scope& operator=(const canvas_scope&) = delete;

            private:
                renderer_target_scope m_target;
        };
    }

    application_adapter::application_adapter(simplex::application* owner, const startup_settings& settings)
        : application(make_config(settings)),
          m_owner(owner), m_canvas_size{settings.canvas_size} {
        neutrino::detail::application_internals::set_frame_hook(
            *this, [this](float dt, const input_snapshot& input) { run_update(dt, input); });
    }

    void application_adapter::ready() {
        auto& renderer = get_renderer();
        m_canvas = neutrino::texture::create(m_canvas_size, texture_access::target);
        if (!m_canvas) {
            throw std::runtime_error("Simplex canvas texture could not be created");
        }
        // A render reset empties the canvas: it comes back as it starts, black
        // and with its logical presentation, and the program draws on it again. Only the picture
        // is lost; simplex records nothing to redraw it from.
        m_canvas->on_lost([size = m_canvas_size](neutrino::texture& canvas) {
            auto target = canvas.bind(neutrino::colors::black);
            checked(neutrino::get_renderer().set_logical_presentation(size.width, size.height,
                                                                      sdlpp::logical_presentation::integer_scale));
        });
        m_builtin_font = neutrino::font::create(bios_font::cga_8x8);
        // The scene the user's callbacks run as: on_create here, on_update in run_update().
        m_scene = std::make_unique <simplex_scene>(*this);

        try {
            canvas_scope canvas(*m_canvas);
            // Logical presentation belongs to each target separately. Keep
            // render_size() meaningful while callbacks draw into the canvas.
            checked(renderer.set_logical_presentation(m_canvas_size.width, m_canvas_size.height,
                                                       sdlpp::logical_presentation::integer_scale));
            checked(renderer.set_draw_color(sdlpp::colors::black));
            checked(renderer.clear());
            m_state = lifecycle::creating;
            {
                neutrino::detail::painter_state_stack::current_scope as_scene(
                    *neutrino::detail::scene_context_access::painter_state_stack_of(m_scene.get()));
                if (!m_owner->on_create()) {
                    throw std::runtime_error("Simplex on_create returned false");
                }
                as_scene.finish("on_create");
            }
            canvas.restore();
            m_state = lifecycle::running;
        } catch (...) {
            stop();
            throw; // The entry point reports initialization failure, then calls teardown.
        }
    }

    std::unique_ptr<base_scene> application_adapter::create_initial_scene() {
        return std::move(m_scene);
    }

    const neutrino::font* application_adapter::builtin_font() const noexcept {
        return m_builtin_font ? &*m_builtin_font : nullptr;
    }

    bool application_adapter::on_close_requested() {
        // Only while the program runs: SDL++ hands no event on once the application stopped,
        // and none arrives before on_create has finished.
        try {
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
            // The canvas persists between frames (simplex::application::on_update promises it), and so does the
            // scene's painter state: no clear here; on_update clears when it wants a fresh frame.
            canvas_scope canvas(*m_canvas);
            bool keep_running = false;
            {
                // The frame hook runs outside the scene stack, so on_update runs as the scene
                // here, as on_create does in ready().
                neutrino::detail::painter_state_stack::current_scope as_scene(
                    *neutrino::detail::scene_context_access::painter_state_stack_of(m_running_scene));
                keep_running = m_owner->on_update(dt, input);
                as_scene.finish("on_update");
            }
            canvas.restore();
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
        // Presenting the canvas is the whole frame: a rejected copy stops the app (the entry point
        // reports it) rather than being logged and skipped like an ordinary draw. The engine's
        // own copy, below the painter: the canvas replaces the frame whatever blend the user's
        // callbacks left in the scene's painter state.
        try {
            auto& native = m_canvas->native();
            const auto size = m_canvas->size();
            const sdlpp::rect <float> whole{0.0f, 0.0f, static_cast <float>(size.width),
                                           static_cast <float>(size.height)};
            const bool presented = native.set_blend_mode(sdlpp::blend_mode::none).has_value()
                                   && get_renderer().copy(native, std::nullopt, whole).has_value();
            if (!presented) {
                fail(std::make_exception_ptr(std::runtime_error("Simplex canvas presentation failed")));
            }
        } catch (...) {
            fail(std::current_exception());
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
                m_owner->on_destroy();
            } catch (const std::exception& error) {
                log_cleanup_error(error.what());
            } catch (...) {
                log_cleanup_error("unknown exception");
            }
        }
        m_scene.reset();                          // a ready() that failed after making it
        m_canvas.reset();
        m_builtin_font.reset();
    }
}
