//
// Created by igor on 20/12/2026.
//

#include <neutrino/window.hh>

#include <string>

#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>

#include "application_internals.hh"
#include "services/service_locator.hh"

namespace neutrino {
    namespace {
        // The running application's window, published from before ready() until after
        // teardown(). ENFORCE: an application runs.
        sdlpp::window& running_window(const char* call) {
            sdlpp::window* const w = service_locator::instance().maybe_window();
            ENFORCE(w != nullptr, call, " needs a running application");
            return *w;
        }

        // The running application: as running_window(), from before ready() until after
        // teardown(). ENFORCE: an application runs.
        const application& running_application(const char* call) {
            running_window(call);
            const application* const app = service_locator::instance().get_application();
            ENFORCE(app != nullptr, call, " needs a running application");
            return *app;
        }
    }

    dim window_size() {
        const auto size = running_window("window_size()").get_size <dim>();
        if (!size) {
            LOG_ERROR("window_size():", size.error());
            return dim{0, 0};
        }
        return *size;
    }

    dim window_pixel_size() {
        const auto size = running_window("window_pixel_size()").get_size_in_pixels <dim>();
        if (!size) {
            LOG_ERROR("window_pixel_size():", size.error());
            return dim{0, 0};
        }
        return *size;
    }

    void set_window_size(dim size) {
        auto& w = running_window("set_window_size()");
        ENFORCE(size.width > 0 && size.height > 0, "set_window_size(): an empty size ",
                size.width, "x", size.height);
        if (const auto done = w.set_size(size); !done) {
            LOG_ERROR("set_window_size():", done.error());
        }
    }

    void set_window_title(std::string_view title) {
        auto& w = running_window("set_window_title()");
        if (const auto done = w.set_title(std::string(title)); !done) {
            LOG_ERROR("set_window_title():", done.error());
        }
    }

    void set_window_icon(const image& icon) {
        auto& w = running_window("set_window_icon()");
        ENFORCE(static_cast <bool>(icon) && icon.width() > 0 && icon.height() > 0,
                "set_window_icon(): the icon holds no pixels");
        if (const auto done = w.set_icon(icon); !done) {
            LOG_ERROR("set_window_icon():", done.error());
        }
    }

    bool is_window_focused() {
        return detail::application_internals::has_focus(running_application("is_window_focused()"));
    }

    float frame_rate() {
        return detail::application_internals::frame_rate(running_application("frame_rate()"));
    }
}
