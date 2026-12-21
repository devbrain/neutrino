//
// The tutorials' launcher, run headless through its real SDL lifecycle: every tutorial opens,
// runs, and goes back to the cards on Escape.
//
#include <doctest/doctest.h>

#include <string>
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

            /// @p n frames. A frame's time is the time since the previous iteration began, and
            /// sdlpp paces every iteration to the config's target_fps (60, the default), so each
            /// frame but the first after the start is longer than a fixed step (1/120 s) and runs
            /// at least one: the scenes act on a key in the frame it is pressed in. No key is
            /// pressed before the first frames().
            void frames(int n) {
                for (int i = 0; i < n && running(); ++i) {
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

            /// A left click at @p x, @p y in render units (the window is twice as large): the
            /// mouse moves there, is pressed in one frame and let go in the next.
            void click(float x, float y) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_MOTION;
                e.motion.x = 2 * x;
                e.motion.y = 2 * y;
                feed(e);
                frames(1);
                for (const bool down : {true, false}) {
                    e = SDL_Event{};
                    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                    e.button.button = SDL_BUTTON_LEFT;
                    e.button.down = down;
                    e.button.clicks = 1;
                    e.button.x = 2 * x;
                    e.button.y = 2 * y;
                    feed(e);
                    frames(1);
                }
            }

            /// P, then Escape twice, in whatever part is open: true when that went back to the
            /// cards, as from a part where P pauses (11, 12); false when it quit, as from one
            /// where P does nothing.
            [[nodiscard]] bool paused_with_p() {
                frames(20);
                press(SDL_SCANCODE_P);
                frames(5);
                press(SDL_SCANCODE_ESCAPE);
                frames(5);
                press(SDL_SCANCODE_ESCAPE);
                frames(5);
                return running();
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
    TEST_CASE("every tutorial's card is registered, in the order of the parts") {
        std::vector <int> parts;
        for (const tutorials::tutorial* t : tutorials::all()) {
            parts.push_back(t->part);
        }
        CHECK(parts == std::vector <int>{1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    }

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
        // The cards, four to a row: 1 4 5 6 / 7 8 9 10 / 11 12 13 14 / 15 16. Left and Right
        // step along that order, from one row's end to the next row's start. Down: part 7; Left:
        // part 6; Right: part 7; Up: part 1; Down three times: parts 7, 11, 15; Left three times:
        // parts 14, 13, 12. Part 12 pauses with P. Had any one arrow been lost, the focus would
        // end on part 8 or 13, where P does not pause.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
                                         SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        REQUIRE(run.paused_with_p());           // part 12 was open: back to the cards
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    // The cards' rows are 90 units high, 98 apart, from y 44; the group shows y 40 to 332. The
    // fourth row (parts 15 and 16) is below it until the cards scroll.
    TEST_CASE("the cards scroll: End shows the last row, below the first screen, where a click opens a card") {
        SUBCASE("End scrolls to the last card: a click on its row's first card opens part 15") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(90, 290);                 // unscrolled, part 11 is there
            run.frames(20);
            run.press(SDL_SCANCODE_P);          // P does nothing in part 15
            run.frames(5);
            run.press(SDL_SCANCODE_ESCAPE);     // a part was open: back to the cards
            run.frames(5);
            REQUIRE(run.running());
            run.press(SDL_SCANCODE_ESCAPE);     // the cards quit
            run.frames(5);
            CHECK_FALSE(run.running());
        }
        SUBCASE("unscrolled, the same click opens part 11") {
            launcher_run run({});
            run.frames(5);
            run.click(90, 290);
            CHECK(run.paused_with_p());
        }
        SUBCASE("Home scrolls back: the same click opens part 11 again") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.press(SDL_SCANCODE_HOME);
            run.frames(5);
            run.click(90, 290);                 // still scrolled, part 15 is there
            CHECK(run.paused_with_p());
        }
    }

    TEST_CASE("Down from the row above the shorter last row goes to the last card") {
        launcher_run run({});
        run.frames(5);
        // Right three times, Down twice: part 14, the third row's fourth card. Down again: the
        // last row has two cards, so part 16, the last. Left: part 15; Up: part 11, which
        // pauses with P. Had Down stayed on part 14, Left and Up would end on part 9; had it
        // gone to part 15, on part 10: neither pauses.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
                                         SDL_SCANCODE_LEFT, SDL_SCANCODE_UP}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        CHECK(run.paused_with_p());
    }

    TEST_CASE("part 11, a pause overlay: Escape resumes, and a second Escape goes back to the cards") {
        launcher_run run({"11"});
        run.frames(20);
        run.press(SDL_SCANCODE_P);
        run.frames(10);
        run.press(SDL_SCANCODE_ESCAPE);         // the overlay pops itself: the lake
        run.frames(5);
        run.press(SDL_SCANCODE_ESCAPE);         // the lake pops itself: the cards
        run.frames(5);
        REQUIRE(run.running());
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(2);
        CHECK_FALSE(run.running());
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
