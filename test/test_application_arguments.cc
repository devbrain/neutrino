//
// application::arguments(): the program's command line, from ready() on.
//
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>

namespace {
    using namespace neutrino;

    struct idle_scene final : base_scene {
        void fixed_update(sim_duration, const input_snapshot&) override {}
        void render() override {}
    };

    // Records what arguments() answers in ready() and in create_initial_scene().
    class arguments_app final : public application {
        public:
            explicit arguments_app(const application_config& cfg)
                : application(cfg) {
            }

            std::vector <std::string> in_ready{"not called"};
            std::vector <std::string> in_initial_scene{"not called"};

        protected:
            void ready() override {
                in_ready = arguments();
            }

            std::unique_ptr <base_scene> create_initial_scene() override {
                in_initial_scene = arguments();
                return std::make_unique <idle_scene>();
            }
    };

    [[nodiscard]] application_config hidden_window() {
        application_config cfg;
        cfg.title = "application arguments";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = window_flags::hidden;
        return cfg;
    }

    // Starts @p app through its real SDL lifecycle on the dummy drivers with @p argc and
    // @p argv, as SDL's entry point does, and shuts it down again.
    void start_and_stop(arguments_app& app, int argc, char* argv[]) {
        SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        auto* base = detail::application_access::base(app);
        base->init_sdl_();
        base->on_init(argc, argv);
        base->on_quit();
        base->shutdown_sdl_();
    }
}

TEST_SUITE("neutrino::application arguments") {
    TEST_CASE("arguments() is the command line after the program's name, from ready() on") {
        std::string program = "neutrino_tutorials";
        std::string part = "6";
        std::string flag = "--fullscreen";
        std::string empty;
        char* argv[] = {program.data(), part.data(), flag.data(), empty.data(), nullptr};
        arguments_app app(hidden_window());
        start_and_stop(app, 4, argv);
        const std::vector <std::string> expected{"6", "--fullscreen", ""};
        CHECK(app.in_ready == expected);
        CHECK(app.in_initial_scene == expected);
    }

    TEST_CASE("a program given no arguments has none, also when started with no argv at all") {
        SUBCASE("only the program's name") {
            std::string program = "neutrino_tutorials";
            char* argv[] = {program.data(), nullptr};
            arguments_app app(hidden_window());
            start_and_stop(app, 1, argv);
            CHECK(app.in_ready.empty());
            CHECK(app.in_initial_scene.empty());
        }
        SUBCASE("no argv") {
            arguments_app app(hidden_window());
            start_and_stop(app, 0, nullptr);
            CHECK(app.in_ready.empty());
            CHECK(app.in_initial_scene.empty());
        }
    }
}
