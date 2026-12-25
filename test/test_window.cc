//
// The window while the application runs (window.hh): its size, title and icon. The window
// itself is internal (video/window_access.hh): reached here only to see what the calls did.
//

#include <doctest/doctest.h>

#include <neutrino/window.hh>
#include <neutrino/video/image/image_builder.hh>
#include <failsafe/logger/backend/capture_backend.hh>

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <string>

#include "test_application.hh"
#include "video/window_access.hh"

namespace {
    const doctest::Contains not_running("needs a running application");

    // The dummy video driver puts a size request into effect at once, as Windows does.
    [[nodiscard]] neutrino::application_config shown_window() {
        neutrino::application_config cfg;
        cfg.title = "window calls";
        cfg.width = 100;
        cfg.height = 80;
        cfg.flags = neutrino::window_flags::none;
        return cfg;
    }

    [[nodiscard]] neutrino::image solid_icon() {
        auto b = neutrino::rgba_image_builder(neutrino::dim{16, 16});
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                b.set(x, y, neutrino::color{200, 40, 40, 255});
            }
        }
        return std::move(b).build();
    }
}

TEST_SUITE("neutrino::window") {
    TEST_CASE("every call needs a running application") {
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::window_size()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::window_pixel_size()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(neutrino::set_window_size({10, 10}), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(neutrino::set_window_title("t"), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(neutrino::set_window_icon(solid_icon()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(neutrino::toggle_fullscreen(), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::is_fullscreen()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::is_window_focused()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::frame_rate()), not_running, std::runtime_error);
    }

    TEST_CASE("window_size is the client area in window coordinates, as configured") {
        neutrino::test::test_application h(shown_window());
        const auto size = neutrino::window_size();
        CHECK(size.width == 100);
        CHECK(size.height == 80);
    }

    // The dummy driver's density is 1, so here the drawable is as large as the client area: this
    // checks the size reported, not that pixels differ from window coordinates.
    TEST_CASE("window_pixel_size is the drawable's size in pixels") {
        neutrino::test::test_application h(shown_window());
        const float density = SDL_GetWindowPixelDensity(neutrino::get_window().get());
        REQUIRE(density > 0.0f);
        const auto pixels = neutrino::window_pixel_size();
        CHECK(pixels.width == static_cast <int>(std::lround(100 * density)));
        CHECK(pixels.height == static_cast <int>(std::lround(80 * density)));
    }

    TEST_CASE("set_window_size asks for a size; window_size reports it once in effect") {
        neutrino::test::test_application h(shown_window());
        neutrino::set_window_size({120, 90});
        const auto size = neutrino::window_size();
        CHECK(size.width == 120);
        CHECK(size.height == 90);
    }

    TEST_CASE("set_window_size refuses an empty size") {
        neutrino::test::test_application h(shown_window());
        const doctest::Contains empty("an empty size");
        CHECK_THROWS_WITH_AS(neutrino::set_window_size({0, 10}), empty, std::runtime_error);
        CHECK_THROWS_WITH_AS(neutrino::set_window_size({10, -1}), empty, std::runtime_error);
        const auto size = neutrino::window_size();
        CHECK(size.width == 100);
        CHECK(size.height == 80);
    }

    TEST_CASE("set_window_title sets the title bar's text, UTF-8") {
        neutrino::test::test_application h(shown_window());
        neutrino::set_window_title("Neutrino \xE2\x80\x94 level 2");
        CHECK(neutrino::get_window().get_title() == "Neutrino \xE2\x80\x94 level 2");
        neutrino::set_window_title("");
        CHECK(neutrino::get_window().get_title().empty());
    }

    TEST_CASE("set_window_icon refuses an empty image, and logs a window system's refusal") {
        neutrino::test::test_application h(shown_window());
        CHECK_THROWS_WITH_AS(neutrino::set_window_icon(neutrino::image{}), doctest::Contains("holds no pixels"),
                             std::runtime_error);
        auto none = neutrino::image::create_rgb(0, 0, neutrino::pixel_format::RGBA8888);
        REQUIRE(none.has_value());
        CHECK_THROWS_WITH_AS(neutrino::set_window_icon(*none), doctest::Contains("holds no pixels"),
                             std::runtime_error);

        // The dummy driver has no window icons: the refusal is logged, and the game goes on.
        failsafe::logger::backends::scoped_log_capture logs;
        CHECK_NOTHROW(neutrino::set_window_icon(solid_icon()));
        CHECK(logs.contains("set_window_icon()"));
    }

    TEST_CASE("is_window_focused follows the window system's focus events for the window") {
        neutrino::test::test_application h(shown_window());
        const SDL_WindowID id = SDL_GetWindowID(neutrino::get_window().get());
        REQUIRE(id != 0);
        SDL_Event e{};
        e.window.windowID = id;
        e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        h.feed(e);
        CHECK_FALSE(neutrino::is_window_focused());
        e.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        h.feed(e);
        CHECK(neutrino::is_window_focused());
        // Another window's focus is not this one's.
        e.window.windowID = id + 1;
        e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        h.feed(e);
        CHECK(neutrino::is_window_focused());
    }

    TEST_CASE("frame_rate is 0 in the first second, then the frames a second the window showed") {
        neutrino::test::test_application h(shown_window());
        CHECK(neutrino::frame_rate() == 0.0f);
        // Real frames, paced to the configured 60 a second, for a little over a second.
        const auto start = std::chrono::steady_clock::now();
        int frames = 0;
        while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(1200)) {
            h.iterate();
            ++frames;
        }
        CHECK(neutrino::frame_rate() > 0.0f);
        CHECK(neutrino::frame_rate() <= static_cast <float>(frames));
    }
}
