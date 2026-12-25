//
// Created by igor on 25/12/2026.
//
// application::on_close_requested: asked when the window or the system asks the program to
// quit; false keeps it running.

#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>

#include "test_application.hh"

namespace {
    struct close_probe {
        int asked = 0;
        bool answer = true;
        bool throws = false;
    };
    close_probe probe;

    class closing_application final : public neutrino::application {
        public:
            using application::application;

        protected:
            bool on_close_requested() override {
                ++probe.asked;
                if (probe.throws) {
                    throw std::runtime_error("the close request failed");
                }
                return probe.answer;
            }

            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <neutrino::test::idle_scene>();
            }
    };

    using closing_harness = neutrino::test::basic_test_application <closing_application>;

    [[nodiscard]] SDL_Event quit_request() {
        SDL_Event e{};
        e.type = SDL_EVENT_QUIT;
        return e;
    }
}

TEST_SUITE("neutrino::application::on_close_requested") {
    TEST_CASE("a quit request asks it: false goes on running, true quits") {
        probe = {};
        closing_harness h("close requests");
        probe.answer = false;
        h.feed(quit_request());
        CHECK(probe.asked == 1);
        CHECK(h.app().is_running());
        probe.answer = true;
        h.feed(quit_request());
        CHECK(probe.asked == 2);
        CHECK_FALSE(h.app().is_running());
    }

    TEST_CASE("quit() is the program's own: it does not ask") {
        probe = {};
        closing_harness h("close requests: quit()");
        h.app().quit();
        CHECK(probe.asked == 0);
        CHECK_FALSE(h.app().is_running());
    }

    TEST_CASE("by default a quit request quits") {
        neutrino::test::test_application h("close requests: the default");
        h.feed(quit_request());
        CHECK_FALSE(h.app().is_running());
    }

    TEST_CASE("an exception from it leaves through the event dispatch") {
        probe = {};
        probe.throws = true;
        closing_harness h("close requests: an exception");
        CHECK_THROWS_WITH_AS(h.feed(quit_request()), "the close request failed", std::runtime_error);
        CHECK(probe.asked == 1);
    }
}
