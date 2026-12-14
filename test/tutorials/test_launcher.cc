//
// The tutorials' launcher, run headless through its real SDL lifecycle: every tutorial opens,
// runs, and goes back to the cards on Escape.
//
#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL.h>
#include <launcher.hh>
#include <neutrino/application.hh>
#include <sdlpp/events/events.hh>

namespace {
    /// The launcher started as `neutrino_tutorials <arguments>` on the dummy drivers. Frames
    /// run as SDL's main loop runs them: the queued events first (scene transitions are
    /// events), then an iteration.
    class launcher_run {
        public:
            explicit launcher_run(std::vector <std::string> arguments)
                : m_arguments(std::move(arguments)) {
                m_arguments.insert(m_arguments.begin(), "neutrino_tutorials");
                std::vector <char*> argv;
                for (std::string& a : m_arguments) {
                    argv.push_back(a.data());
                }
                argv.push_back(nullptr);
                auto* base = neutrino::detail::application_access::base(m_app);
                base->init_sdl_();
                base->on_init(static_cast <int>(m_arguments.size()), argv.data());
            }

            ~launcher_run() {
                auto* base = neutrino::detail::application_access::base(m_app);
                base->on_quit();
                base->shutdown_sdl_();
            }

            launcher_run(const launcher_run&) = delete;
            launcher_run& operator =(const launcher_run&) = delete;

            /// @p n frames, each longer than a fixed step (1/120 s), so each runs at least one:
            /// a frame without a step would not show its key presses to the scenes.
            void frames(int n) {
                for (int i = 0; i < n && running(); ++i) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {
                        feed(e);
                    }
                    neutrino::detail::application_access::base(m_app)->on_iterate();
                }
            }

            /// A key pressed in one frame and let go in the next.
            void press(SDL_Scancode scancode) {
                key(scancode, true);
                frames(1);
                key(scancode, false);
                frames(1);
            }

            [[nodiscard]] bool running() const {
                return m_app.is_running();
            }

        private:
            void key(SDL_Scancode scancode, bool down) {
                SDL_Event e{};
                e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                e.key.scancode = scancode;
                e.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
                e.key.down = down;
                feed(e);
            }

            void feed(const SDL_Event& e) {
                neutrino::detail::application_access::base(m_app)->on_event(sdlpp::event(e));
            }

            std::vector <std::string> m_arguments;
            tutorials::launcher m_app;
    };
}

TEST_SUITE("tutorials::launcher") {
    TEST_CASE("each tutorial opens from the command line and runs; Escape goes back to the cards") {
        for (const tutorials::tutorial* t : tutorials::all()) {
            CAPTURE(t->part);
            launcher_run run({std::to_string(t->part)});
            run.frames(60);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the tutorial pops itself: the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("the cards: Enter opens the focused card, the arrows move the focus, Escape quits") {
        launcher_run run({});
        run.frames(5);
        run.press(SDL_SCANCODE_RETURN);         // the first card has the focus: part 1
        run.frames(30);
        REQUIRE(run.running());
        run.press(SDL_SCANCODE_ESCAPE);         // back to the cards
        run.frames(5);
        REQUIRE(run.running());
        // Right, Right, Down, Down, Left: part 12, the third row's second card. Its P pauses it,
        // so it takes two Escapes to leave; a missed arrow lands on a card that has no pause
        // (part 1, 4, 5, 10 or 13), which the first Escape leaves and the second quits.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        run.frames(20);
        run.press(SDL_SCANCODE_P);
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);         // resumes
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);         // back to the cards
        run.frames(5);
        REQUIRE(run.running());
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    TEST_CASE("a pause overlay: Escape resumes, and a second Escape goes back to the cards") {
        for (const char* part : {"11", "12"}) {
            CAPTURE(part);
            launcher_run run({part});
            run.frames(20);
            run.press(SDL_SCANCODE_P);
            run.frames(10);
            run.press(SDL_SCANCODE_ESCAPE);     // the overlay pops itself: the lake
            run.frames(5);
            run.press(SDL_SCANCODE_ESCAPE);     // the lake pops itself: the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("arguments that name no part show the cards") {
        for (const std::vector <std::string>& arguments :
             {std::vector <std::string>{"99"}, std::vector <std::string>{"six"}, std::vector <std::string>{"6", "7"}}) {
            CAPTURE(arguments.front());
            launcher_run run(arguments);
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards were on top: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}
