//
// Created by igor on 18/10/2026.
//

#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>

#include <failsafe/enforce.hh>
#include <neutrino/simplex/application.hh>
#include "simplex/detail/application_access.hh"
#include "simplex/detail/application_adapter.hh"

namespace neutrino::simplex {
    struct application::impl {
        // The settings, until startup makes the engine application from them.
        std::optional <dim> m_canvas_size;
        std::string m_title;
        float m_scale = 1.0f;
        std::unique_ptr <detail::application_adapter> m_app;

        void check_not_started(const char* setter) const {
            ENFORCE(!m_app, std::string(setter)
                            + " is for before startup: call it in the constructor, or let SIMPLEX_MAIN call it");
        }
    };

    application::application()
        : m_pimpl(std::make_unique <impl>()) {
    }

    application::~application() = default;

    void application::set_canvas_size(int width_px, int height_px) {
        m_pimpl->check_not_started("set_canvas_size()");
        if (width_px <= 0 || height_px <= 0) {
            throw std::invalid_argument("Simplex canvas size must be positive");
        }
        m_pimpl->m_canvas_size = dim{width_px, height_px};
    }

    void application::set_title(std::string title) {
        m_pimpl->check_not_started("set_title()");
        m_pimpl->m_title = std::move(title);
    }

    void application::set_scale(float scale) {
        m_pimpl->check_not_started("set_scale()");
        if (!std::isfinite(scale) || scale <= 0.0f) {
            throw std::invalid_argument("Simplex scale must be finite and positive");
        }
        m_pimpl->m_scale = scale;
    }

    const std::vector <std::string>& application::arguments() const noexcept {
        static const std::vector <std::string> none;
        return m_pimpl->m_app ? m_pimpl->m_app->arguments() : none;
    }

    bool application::on_create() {
        return true;
    }

    void application::on_destroy() {
    }

    void detail::application_access::launch(application& app) {
        auto& settings = *app.m_pimpl;
        ENFORCE(!settings.m_app, "the Simplex application has already started");
        ENFORCE(settings.m_canvas_size.has_value(),
                "the Simplex canvas has no size: set it with set_canvas_size() before startup (SIMPLEX_MAIN does)");
        settings.m_app = std::make_unique <application_adapter>(&app, settings.m_canvas_size->width,
                                                                settings.m_canvas_size->height,
                                                                settings.m_title, settings.m_scale);
    }

    detail::application_adapter& detail::application_access::adapter(application& app) noexcept {
        return *app.m_pimpl->m_app;
    }

    sdlpp::abstract_application* detail::application_access::runtime(application& app) noexcept {
        return neutrino::detail::application_access::base(*app.m_pimpl->m_app);
    }
}
