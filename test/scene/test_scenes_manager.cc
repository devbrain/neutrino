//
// Tests for scenes_manager's shutdown path.
//
// finish() runs at application shutdown, while the renderer and audio are still alive, and the
// application's own teardown() runs immediately after it. That ordering is a contract: teardown
// may release assets the scenes were using, which is only safe if finish() actually emptied the
// stack. A scene whose on_exit throws must therefore not be able to strand itself -- or anything
// beneath it -- on the stack.
//
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <exception>
#include <memory>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL.h>
#include <sdlpp/events/events.hh>

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/texture/screenshot.hh>

#include "scene/scenes_manager.hh"        // internal: the shutdown path under test
#include "services/service_locator.hh"    // ...reached through the app's own instance
#include "test_application.hh"

using namespace neutrino;

namespace {
    // Records its own exit into a shared log, so the test can see the whole stack drain in order.
    class recording_scene : public base_scene {
        public:
            recording_scene(std::vector <int>& log, int id, bool throw_on_exit)
                : m_log(log), m_id(id), m_throw(throw_on_exit) {
            }

            void on_exit() override {
                m_log.push_back(m_id);
                if (m_throw) {
                    throw std::runtime_error("scene refused to exit");
                }
            }

            void fixed_update(sim_duration, const input_snapshot&) override {}
            void render() override {}

        private:
            std::vector <int>& m_log;
            int m_id;
            bool m_throw;
    };

    // What one scene saw during a test. Owned by the test (declared before the application, so it
    // outlives the scene that writes to it).
    struct probe_counts {
        int updates = 0;
        int live_input = 0; // updates that received the frame's real snapshot
        int renders = 0;
        int pauses = 0;
        int resumes = 0;
        int actions = 0;
        int enters = 0;
        int exits = 0;
        int resizes = 0;
    };

    // A scene with chosen flags that records every call the manager makes on it. Renders also go
    // to a shared log, so the bottom-to-top draw order can be checked.
    class flagged_scene : public base_scene {
        public:
            flagged_scene(scene_flags flags, probe_counts& counts, const input_snapshot* live,
                          std::vector <std::string>* render_log = nullptr, std::string name = {})
                : m_flags(flags), m_counts(counts), m_live(live), m_render_log(render_log),
                  m_name(std::move(name)) {
            }

            [[nodiscard]] scene_flags flags() const override { return m_flags; }

            // To change the flags while the scene is on the stack, which fails (R55).
            void set_flags(scene_flags flags) { m_flags = flags; }
            // Flags to switch to inside the next handle_event.
            void set_flags_on_action(scene_flags flags) { m_flags_on_action = flags; }

            void fixed_update(sim_duration, const input_snapshot& in) override {
                ++m_counts.updates;
                if (&in == m_live) {
                    ++m_counts.live_input;
                }
            }

            void render() override {
                ++m_counts.renders;
                if (m_render_log) {
                    m_render_log->push_back(m_name);
                }
            }

            void on_pause() override { ++m_counts.pauses; }
            void on_resume() override { ++m_counts.resumes; }
            void on_enter() override { ++m_counts.enters; }
            void on_exit() override { ++m_counts.exits; }
            void on_resize(dim) override { ++m_counts.resizes; }
            void handle_event(const event&) override {
                ++m_counts.actions;
                if (m_flags_on_action) {
                    m_flags = *m_flags_on_action;
                    m_flags_on_action.reset();
                }
            }

        private:
            scene_flags m_flags;
            std::optional <scene_flags> m_flags_on_action;
            probe_counts& m_counts;
            const input_snapshot* m_live;
            std::vector <std::string>* m_render_log;
            std::string m_name;
    };

    constexpr auto both = scene_flags::hides_below | scene_flags::pauses_below;

    // The application's scenes_manager with an empty stack. scenes_manager is a singleton (its ctor
    // ENFORCEs that no other exists), so tests drive the one the test application owns -- after
    // clearing the idle first scene the harness installs, so each test builds its own stack.
    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    // One frame: a fixed step with the given live snapshot, then a render.
    void frame(scenes_manager& mgr, const input_snapshot& live) {
        mgr.fixed_update(sim_duration{1.0f / 60.0f}, live);
        mgr.render();
    }

    // A key press delivered straight to the manager, as the main loop delivers raw events.
    void key_event(scenes_manager& mgr) {
        SDL_Event raw{};
        raw.type = SDL_EVENT_KEY_DOWN;
        mgr.handle_event(sdlpp::event(raw));
    }

    // Transition requests are only queued; deliver them the way the main loop does. The main loop
    // contains each event's exception (application::event) and keeps polling, so this does too and
    // rethrows the first one at the end. Stopping at a throw would leave SDL's poll sentinel in the
    // queue, and the next drain would end at it before reaching the events queued after it.
    void deliver(scenes_manager& mgr) {
        std::exception_ptr failure;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            try {
                mgr.handle_event(sdlpp::event(ev));
            } catch (...) {
                if (!failure) {
                    failure = std::current_exception();
                }
            }
        }
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

    void pop_now(scenes_manager& mgr) {
        scenes_manager::pop_scene();
        deliver(mgr);
    }

    void push_now(scenes_manager& mgr, std::unique_ptr <base_scene> scene) {
        neutrino::push_scene(std::move(scene));
        deliver(mgr);
    }

    void replace_now(scenes_manager& mgr, std::unique_ptr <base_scene> scene) {
        neutrino::replace_scene(std::move(scene));
        deliver(mgr);
    }

    void pin_now(scenes_manager& mgr, std::unique_ptr <base_scene> scene) {
        neutrino::pin_scene(std::move(scene));
        deliver(mgr);
    }

    void unpin_now(scenes_manager& mgr) {
        neutrino::unpin_scene();
        deliver(mgr);
    }
    // A scene that logs its lifecycle calls as "name:call", in order.
    class logging_scene : public base_scene {
        public:
            logging_scene(scene_flags flags, std::vector <std::string>& log, std::string name)
                : m_flags(flags), m_log(log), m_name(std::move(name)) {
            }
            [[nodiscard]] scene_flags flags() const override { return m_flags; }
            void on_enter() override { m_log.push_back(m_name + ":enter"); }
            void on_exit() override { m_log.push_back(m_name + ":exit"); }
            void on_pause() override { m_log.push_back(m_name + ":pause"); }
            void on_resume() override { m_log.push_back(m_name + ":resume"); }
            void fixed_update(sim_duration, const input_snapshot&) override {}
            void render() override {}
        private:
            scene_flags m_flags;
            std::vector <std::string>& m_log;
            std::string m_name;
    };

    // A scene whose fixed_update, render or on_pause throws, as told.
    class throwing_scene : public base_scene {
        public:
            enum class where { update, render, pause, event };
            throwing_scene(scene_flags flags, where at, probe_counts& counts)
                : m_flags(flags), m_at(at), m_counts(counts) {
            }
            [[nodiscard]] scene_flags flags() const override { return m_flags; }
            void on_exit() override { ++m_counts.exits; }
            void on_pause() override {
                if (m_at == where::pause) {
                    throw std::runtime_error("cannot pause");
                }
                ++m_counts.pauses;
            }
            void fixed_update(sim_duration, const input_snapshot&) override {
                if (m_at == where::update) {
                    throw std::runtime_error("broken update");
                }
            }
            void render() override {
                if (m_at == where::render) {
                    throw std::runtime_error("broken render");
                }
            }
            void handle_event(const event&) override {
                if (m_at == where::event) {
                    throw std::runtime_error("broken event");
                }
            }
        private:
            scene_flags m_flags;
            where m_at;
            probe_counts& m_counts;
    };
} // namespace

TEST_SUITE("neutrino::scene scenes_manager shutdown") {
    TEST_CASE("finish drains the whole stack even when a scene's on_exit throws") {
        neutrino::test::test_application app("scenes_manager finish test");
        scenes_manager& mgr = empty_manager();

        std::vector <int> exited;
        mgr.push_scene_sync(std::make_unique <recording_scene>(exited, 0, /*throw=*/false));
        mgr.push_scene_sync(std::make_unique <recording_scene>(exited, 1, /*throw=*/true));
        mgr.push_scene_sync(std::make_unique <recording_scene>(exited, 2, /*throw=*/false));
        REQUIRE_FALSE(mgr.empty());

        CHECK_NOTHROW(mgr.finish());

        // Top-to-bottom, and the thrower does not stop the ones underneath it. Before the
        // per-scene guard, the throw escaped finish() with scenes 1 and 0 still on the stack --
        // and shutdown carried on regardless, so application::teardown() would then free assets
        // those two still referenced.
        REQUIRE(exited.size() == 3);
        CHECK(exited[0] == 2);
        CHECK(exited[1] == 1); // threw
        CHECK(exited[2] == 0); // still exited
        CHECK(mgr.empty());    // the postcondition teardown depends on
    }

    TEST_CASE("finish on an empty stack is a no-op") {
        neutrino::test::test_application app("scenes_manager empty finish test");
        scenes_manager& mgr = empty_manager();
        CHECK_NOTHROW(mgr.finish());
        CHECK(mgr.empty());
    }
}

// The two scene_flags bits are independent: hides_below stops the scenes below from being drawn,
// pauses_below stops them from being updated. The scene that carries a flag is itself always
// updated and drawn -- the flag is about what lies beneath it.
TEST_SUITE("neutrino::scene scenes_manager flags") {
    TEST_CASE("a single scene with the default flags is updated and rendered") {
        probe_counts only;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager single scene");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, only, &live));

        frame(mgr, live);
        frame(mgr, live);

        CHECK(only.updates == 2);
        CHECK(only.live_input == 2);
        CHECK(only.renders == 2);
        mgr.finish();
    }

    TEST_CASE("each flag combination on the top scene") {
        probe_counts below;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager flag combinations");
        scenes_manager& mgr = empty_manager();

        scene_flags top_flags = scene_flags::none;
        bool below_updated = false;
        bool below_rendered = false;
        SUBCASE("none: the scene below is updated and drawn") {
            top_flags = scene_flags::none;
            below_updated = true;
            below_rendered = true;
        }
        SUBCASE("hides_below: the scene below is updated but not drawn") {
            top_flags = scene_flags::hides_below;
            below_updated = true;
            below_rendered = false;
        }
        SUBCASE("pauses_below: the scene below is drawn but frozen") {
            top_flags = scene_flags::pauses_below;
            below_updated = false;
            below_rendered = true;
        }
        SUBCASE("both: the scene below is neither updated nor drawn") {
            top_flags = both;
            below_updated = false;
            below_rendered = false;
        }

        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(top_flags, top, &live));
        frame(mgr, live);

        CHECK(top.updates == 1);
        CHECK(top.renders == 1);
        CHECK(top.live_input == 1);
        CHECK(below.updates == (below_updated ? 1 : 0));
        CHECK(below.renders == (below_rendered ? 1 : 0));
        // Even when updated, a covered scene never sees the frame's real input.
        CHECK(below.live_input == 0);
        mgr.finish();
    }

    TEST_CASE("scenes are drawn bottom to top") {
        probe_counts a;
        probe_counts b;
        probe_counts c;
        std::vector <std::string> drawn;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager draw order");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, a, &live, &drawn, "a"));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, b, &live, &drawn, "b"));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, c, &live, &drawn, "c"));

        mgr.render();

        CHECK(drawn == std::vector <std::string>{"a", "b", "c"});
        mgr.finish();
    }

    TEST_CASE("each walk stops at the nearest scene carrying its flag") {
        // bottom: both, mid: pauses_below, top: hides_below.
        //   update walks down to mid (nearest pauses_below): mid and top update, bottom is frozen.
        //   render walks down to top (nearest hides_below): only top is drawn.
        probe_counts bottom;
        probe_counts mid;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager independent walks");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, bottom, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::pauses_below, mid, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::hides_below, top, &live));

        frame(mgr, live);

        CHECK(bottom.updates == 0);
        CHECK(bottom.renders == 0);
        CHECK(mid.updates == 1);
        CHECK(mid.live_input == 0);
        CHECK(mid.renders == 0);
        CHECK(top.updates == 1);
        CHECK(top.live_input == 1);
        CHECK(top.renders == 1);
        mgr.finish();
    }

    TEST_CASE("a flag deep in the stack still bounds the walk") {
        // bottom: both, then two overlays with no flags: everything from bottom up runs.
        probe_counts bottom;
        probe_counts mid;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager deep walk");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, bottom, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, mid, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, top, &live));

        frame(mgr, live);

        CHECK(bottom.updates == 1);
        CHECK(bottom.renders == 1);
        CHECK(mid.updates == 1);
        CHECK(mid.renders == 1);
        CHECK(top.updates == 1);
        CHECK(top.renders == 1);
        CHECK(bottom.live_input + mid.live_input == 0);
        CHECK(top.live_input == 1);
        mgr.finish();
    }

    TEST_CASE("only the top scene receives events") {
        probe_counts below;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager event routing");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, top, &live));

        SDL_Event raw{};
        raw.type = SDL_EVENT_KEY_DOWN;
        mgr.handle_event(sdlpp::event(raw));

        CHECK(top.actions == 1);
        CHECK(below.actions == 0);
        mgr.finish();
    }

    TEST_CASE("on_pause / on_resume follow pauses_below, not hides_below") {
        probe_counts below;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pause follows pauses_below");
        scenes_manager& mgr = empty_manager();

        scene_flags top_flags = scene_flags::none;
        int expected = 0;
        SUBCASE("none: not paused") {
            top_flags = scene_flags::none;
            expected = 0;
        }
        SUBCASE("hides_below: hidden but still updating, so not paused") {
            top_flags = scene_flags::hides_below;
            expected = 0;
        }
        SUBCASE("pauses_below: a pause menu freezes the scene below, so it is paused") {
            top_flags = scene_flags::pauses_below;
            expected = 1;
        }
        SUBCASE("both: paused") {
            top_flags = both;
            expected = 1;
        }

        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(top_flags, top, &live));
        CHECK(below.pauses == expected);
        CHECK(below.resumes == 0);

        pop_now(mgr);

        CHECK(below.pauses == expected);
        CHECK(below.resumes == expected);
        mgr.finish();
    }

    TEST_CASE("a scene whose on_enter throws: the exception leaves the change, nothing is rolled back") {
        // R57: a scene that throws ends the application. It stays on the stack, and the
        // application's shutdown (finish) gives it on_exit with the others.
        class failing_scene : public base_scene {
            public:
                explicit failing_scene(int& exits) : m_exits(exits) {}
                [[nodiscard]] scene_flags flags() const override { return scene_flags::pauses_below; }
                void on_enter() override { throw std::runtime_error("cannot enter"); }
                void on_exit() override { ++m_exits; }
                void fixed_update(sim_duration, const input_snapshot&) override {}
                void render() override {}
            private:
                int& m_exits;
        };

        probe_counts below;
        int failed_exits = 0;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager on_enter throws");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));

        SUBCASE("pushed") {
            CHECK_THROWS_WITH(mgr.push_scene_sync(std::make_unique <failing_scene>(failed_exits)),
                              doctest::Contains("cannot enter"));
        }
        SUBCASE("pinned") {
            CHECK_THROWS_WITH(pin_now(mgr, std::make_unique <failing_scene>(failed_exits)),
                              doctest::Contains("cannot enter"));
        }
        CHECK(below.pauses == 1);          // told before the on_enter that threw
        mgr.finish();
        CHECK(failed_exits == 1);
        CHECK(below.resumes == 0);
        CHECK(below.exits == 1);
    }

    TEST_CASE("a full-screen scene pauses and resumes the scene below") {
        probe_counts below;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pause resume");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, top, &live));
        CHECK(below.pauses == 1);
        CHECK(below.resumes == 0);

        pop_now(mgr);

        CHECK(below.pauses == 1);
        CHECK(below.resumes == 1);
        frame(mgr, live); // the resumed scene is the top again: updated with live input
        CHECK(below.updates == 1);
        CHECK(below.live_input == 1);
        mgr.finish();
    }

    TEST_CASE("an overlay with no flags neither pauses nor resumes the scene below") {
        probe_counts below;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager overlay");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, below, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, top, &live));
        pop_now(mgr);

        CHECK(below.pauses == 0);
        CHECK(below.resumes == 0);
        mgr.finish();
    }

    using strings = std::vector <std::string>;

    TEST_CASE("under a pause menu, a busy spinner and the game below it both get on_pause") {
        // R29: a scene is told when it stops being updated, not only the one directly below.
        probe_counts game;
        probe_counts spinner;
        probe_counts menu;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pause under a spinner");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, spinner, &live));
        CHECK(game.pauses == 0);

        push_now(mgr, std::make_unique <flagged_scene>(scene_flags::pauses_below, menu, &live));
        CHECK(spinner.pauses == 1);
        CHECK(game.pauses == 1);

        pop_now(mgr);
        CHECK(spinner.resumes == 1);
        CHECK(game.resumes == 1);
        mgr.finish();
    }

    TEST_CASE("the scenes a push stops are told before its on_enter, those a pop starts after its on_exit") {
        strings log;
        neutrino::test::test_application app("scenes_manager pause order");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <logging_scene>(both, log, "game"));
        mgr.push_scene_sync(std::make_unique <logging_scene>(scene_flags::none, log, "spinner"));
        log.clear();
        push_now(mgr, std::make_unique <logging_scene>(scene_flags::pauses_below, log, "menu"));
        pop_now(mgr);
        // Paused from the top down, resumed from the bottom up.
        CHECK(log == strings{"spinner:pause", "game:pause", "menu:enter", "menu:exit", "game:resume",
                             "spinner:resume"});
        mgr.finish();
    }

    TEST_CASE("replace follows pauses_below too") {
        probe_counts game;
        probe_counts first;
        probe_counts second;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager replace pauses");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::pauses_below, first, &live));
        CHECK(game.pauses == 1);

        replace_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, second, &live));
        CHECK(game.resumes == 1); // an overlay in place of the pause menu: the game runs again
        replace_now(mgr, std::make_unique <flagged_scene>(scene_flags::pauses_below, first, &live));
        CHECK(game.pauses == 2);
        mgr.finish();
    }

    TEST_CASE("a throwing on_pause leaves the change: the scene being pushed never enters") {
        probe_counts broken;
        probe_counts game;
        probe_counts menu;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager throwing on_pause");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        mgr.push_scene_sync(std::make_unique <throwing_scene>(scene_flags::none, throwing_scene::where::pause,
                                                              broken));
        CHECK_THROWS_WITH(push_now(mgr, std::make_unique <flagged_scene>(scene_flags::pauses_below, menu, &live)),
                          doctest::Contains("cannot pause"));
        CHECK(menu.enters == 0);
        CHECK(game.pauses == 0);           // told from the top down: the change stopped above it
        mgr.finish();
        CHECK(menu.exits == 0);            // it was never on the stack
        CHECK(broken.exits == 1);
        CHECK(game.exits == 1);
    }

    TEST_CASE("a screenshot taken in on_pause shows only scenes that have entered") {
        // The scenes a change pauses are told while neither the leaving scene nor the entering
        // one is on the stack (R29).
        struct log_t {
            int screenshots = 0;
            bool drawn_unentered = false;
        };
        class capturing_scene : public base_scene {
            public:
                explicit capturing_scene(log_t& log) : m_log(log) {}
                void on_pause() override {
                    (void) neutrino::screenshot();
                    ++m_log.screenshots;
                }
                void fixed_update(sim_duration, const input_snapshot&) override {}
                void render() override {}
            private:
                log_t& m_log;
        };
        // Drawn only between its on_enter and its on_exit.
        class checked_scene : public base_scene {
            public:
                checked_scene(scene_flags flags, log_t& log) : m_flags(flags), m_log(log) {}
                [[nodiscard]] scene_flags flags() const override { return m_flags; }
                void on_enter() override { m_entered = true; }
                void on_exit() override { m_entered = false; }
                void fixed_update(sim_duration, const input_snapshot&) override {}
                void render() override {
                    if (!m_entered) {
                        m_log.drawn_unentered = true;
                    }
                }
            private:
                scene_flags m_flags;
                log_t& m_log;
                bool m_entered = false;
        };

        log_t log;
        neutrino::test::test_application app("scenes_manager screenshot in on_pause");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <capturing_scene>(log));
        SUBCASE("a pause menu pushed") {
            push_now(mgr, std::make_unique <checked_scene>(scene_flags::pauses_below, log));
        }
        SUBCASE("an overlay replaced by a pause menu") {
            push_now(mgr, std::make_unique <checked_scene>(scene_flags::none, log));
            replace_now(mgr, std::make_unique <checked_scene>(scene_flags::pauses_below, log));
        }
        SUBCASE("a pausing scene pinned") {
            pin_now(mgr, std::make_unique <checked_scene>(scene_flags::pauses_below, log));
        }
        CHECK(log.screenshots == 1);
        CHECK_FALSE(log.drawn_unentered);
        mgr.finish();
    }
}

// passes_input: the scene sees the live input and the events and passes them on to the scene
// below. Input runs from the top down through such scenes, stops at the first scene without the
// flag, and never reaches a scene paused by pauses_below.
TEST_SUITE("neutrino::scene scenes_manager passes_input") {
    TEST_CASE("the live snapshot follows passes_input down the stack") {
        probe_counts game;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager passes_input snapshot");
        scenes_manager& mgr = empty_manager();

        scene_flags top_flags = scene_flags::none;
        int game_updates = 0;
        int game_live = 0;
        SUBCASE("passes_input (an FPS counter): both see the live input") {
            top_flags = scene_flags::passes_input;
            game_updates = 1;
            game_live = 1;
        }
        SUBCASE("none (a busy spinner): the game updates with neutral input") {
            top_flags = scene_flags::none;
            game_updates = 1;
            game_live = 0;
        }
        SUBCASE("pauses_below (a pause menu): the game is not updated") {
            top_flags = scene_flags::pauses_below;
            game_updates = 0;
            game_live = 0;
        }
        SUBCASE("pauses_below | passes_input: a paused scene gets no input") {
            top_flags = scene_flags::pauses_below | scene_flags::passes_input;
            game_updates = 0;
            game_live = 0;
        }

        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(top_flags, top, &live));
        frame(mgr, live);

        CHECK(top.updates == 1);
        CHECK(top.live_input == 1);
        CHECK(game.updates == game_updates);
        CHECK(game.live_input == game_live);
        mgr.finish();
    }

    TEST_CASE("events follow the same chain as the live snapshot") {
        probe_counts game;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager passes_input events");
        scenes_manager& mgr = empty_manager();

        scene_flags top_flags = scene_flags::none;
        int game_actions = 0;
        SUBCASE("passes_input: the scene below gets the event too") {
            top_flags = scene_flags::passes_input;
            game_actions = 1;
        }
        SUBCASE("none: the event stops at the top scene") {
            top_flags = scene_flags::none;
            game_actions = 0;
        }
        SUBCASE("pauses_below | passes_input: a paused scene gets no events") {
            top_flags = scene_flags::pauses_below | scene_flags::passes_input;
            game_actions = 0;
        }

        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(top_flags, top, &live));
        key_event(mgr);

        CHECK(top.actions == 1);
        CHECK(game.actions == game_actions);
        mgr.finish();
    }

    TEST_CASE("input stops at the first scene without passes_input") {
        // bottom: both, mid: none, top: passes_input. All three update (the only pauses_below is
        // at the bottom); top and mid see the live input and the event, bottom sees neither.
        probe_counts bottom;
        probe_counts mid;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager passes_input chain");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, bottom, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, mid, &live));
        mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::passes_input, top, &live));

        frame(mgr, live);
        key_event(mgr);

        CHECK(top.live_input == 1);
        CHECK(mid.live_input == 1);
        CHECK(bottom.updates == 1);
        CHECK(bottom.live_input == 0);
        CHECK(top.actions == 1);
        CHECK(mid.actions == 1);
        CHECK(bottom.actions == 0);
        mgr.finish();
    }

    TEST_CASE("a scene's flags are fixed while it is on the stack: a change fails at the next read") {
        probe_counts game;
        probe_counts top;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager fixed flags");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        auto scene = std::make_unique <flagged_scene>(scene_flags::passes_input, top, &live);
        flagged_scene* const raw = scene.get();
        mgr.push_scene_sync(std::move(scene));
        frame(mgr, live);
        CHECK(game.live_input == 1);

        const auto failure = [](const std::function <void()>& call) -> std::string {
            try {
                call();
            } catch (const std::exception& e) {
                return e.what();
            }
            return {};
        };
        SUBCASE("between frames: the next update fails, naming the change") {
            raw->set_flags(scene_flags::none);
            const std::string why = failure([&] { mgr.fixed_update(sim_duration{1.0f / 60.0f}, live); });
            CHECK(why.find("changed while it is on the stack") != std::string::npos);
            CHECK(why.find("from passes_input to none") != std::string::npos);
        }
        SUBCASE("hides_below: the next frame's plan fails") {
            raw->set_flags(scene_flags::passes_input | scene_flags::hides_below);
            CHECK(failure([&] { mgr.render(); }).find("from passes_input to hides_below | passes_input")
                  != std::string::npos);
        }
        SUBCASE("inside handle_event: that event was routed by the flags it had, the next fails") {
            raw->set_flags_on_action(scene_flags::none);
            key_event(mgr);
            CHECK(top.actions == 1);
            CHECK(game.actions == 1);
            CHECK_FALSE(failure([&] { key_event(mgr); }).empty());
            CHECK(game.actions == 1);
        }
        raw->set_flags(scene_flags::passes_input); // back as it entered, so finish() can run
        mgr.finish();
    }

    TEST_CASE("a change of the stack reads the flags first: a changed one fails before anything changes") {
        // A change reads the flags of the stack as it will be, from the top down to the topmost
        // scene with pauses_below: here down to the overlay, whose flags changed.
        probe_counts game;
        probe_counts overlay;
        probe_counts menu;
        probe_counts spinner;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager flags read first");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        auto scene = std::make_unique <flagged_scene>(scene_flags::none, overlay, &live);
        flagged_scene* const raw = scene.get();
        mgr.push_scene_sync(std::move(scene));

        SUBCASE("a push: the pushed scene never enters") {
            raw->set_flags(scene_flags::hides_below);
            CHECK_THROWS_WITH(mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::none, spinner, &live)),
                              doctest::Contains("changed while it is on the stack"));
            CHECK(spinner.enters == 0);
        }
        SUBCASE("a pop: the popped scene stays, the scenes below stay paused") {
            mgr.push_scene_sync(std::make_unique <flagged_scene>(scene_flags::pauses_below, menu, &live));
            REQUIRE(overlay.pauses == 1);
            raw->set_flags(scene_flags::hides_below);
            CHECK_THROWS_WITH(pop_now(mgr), doctest::Contains("changed while it is on the stack"));
            CHECK(menu.exits == 0);
            CHECK(overlay.resumes == 0);
        }
        raw->set_flags(scene_flags::none); // back as it entered, so finish() can run
        mgr.finish();
        CHECK(spinner.exits == 0);         // never on the stack
        CHECK(overlay.exits == 1);
        CHECK(game.exits == 1);
    }
}

// The pinned scene: one slot above the stack. push, pop and replace act below it; otherwise it is
// the topmost scene, with all its flags.
TEST_SUITE("neutrino::scene scenes_manager pinned scene") {
    using strings = std::vector <std::string>;

    TEST_CASE("the pinned scene stays above scenes pushed after it") {
        probe_counts game;
        probe_counts menu;
        probe_counts fps;
        strings drawn;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pinned above pushes");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live, &drawn, "game"));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::passes_input, fps, &live, &drawn, "fps"));
        push_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, menu, &live, &drawn, "menu"));

        mgr.render();
        CHECK(drawn == strings{"game", "menu", "fps"});

        // The pinned scene is the top of the input chain: it passes the input on to the menu.
        mgr.fixed_update(sim_duration{1.0f / 60.0f}, live);
        CHECK(fps.live_input == 1);
        CHECK(menu.live_input == 1);
        CHECK(game.live_input == 0);
        mgr.finish();
    }

    TEST_CASE("pop and replace act below the pinned scene") {
        probe_counts game;
        probe_counts menu;
        probe_counts level;
        probe_counts fps;
        strings drawn;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pop and replace below the pin");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live, &drawn, "game"));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::passes_input, fps, &live, &drawn, "fps"));
        push_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, menu, &live, &drawn, "menu"));

        pop_now(mgr);
        CHECK(menu.exits == 1);
        CHECK(fps.exits == 0);

        replace_now(mgr, std::make_unique <flagged_scene>(both, level, &live, &drawn, "level"));
        CHECK(game.exits == 1);
        CHECK(level.enters == 1);
        CHECK(fps.exits == 0);

        mgr.render();
        CHECK(drawn == strings{"level", "fps"});
        mgr.finish();
    }

    TEST_CASE("with only the pinned scene left, pop and replace are errors") {
        probe_counts fps;
        probe_counts other;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager nothing below the pin");
        scenes_manager& mgr = empty_manager();
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::passes_input, fps, &live));

        CHECK_THROWS(pop_now(mgr));
        CHECK_THROWS(replace_now(mgr, std::make_unique <flagged_scene>(both, other, &live)));
        CHECK(fps.exits == 0);
        CHECK(other.enters == 0);
        CHECK_FALSE(mgr.empty());
        mgr.finish();
    }

    TEST_CASE("a pause menu pushed below the pinned scene pauses the active scene") {
        probe_counts game;
        probe_counts menu;
        probe_counts fps;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pause below the pin");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::passes_input, fps, &live));

        push_now(mgr, std::make_unique <flagged_scene>(scene_flags::pauses_below, menu, &live));
        CHECK(game.pauses == 1);
        CHECK(fps.pauses == 0);

        pop_now(mgr);
        CHECK(game.resumes == 1);
        CHECK(fps.resumes == 0);
        mgr.finish();
    }

    TEST_CASE("a pinned scene with pauses_below pauses the stack, and unpinning resumes it") {
        probe_counts game;
        probe_counts console;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pausing pin");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::pauses_below, console, &live));
        CHECK(game.pauses == 1);

        frame(mgr, live);
        CHECK(console.updates == 1);
        CHECK(console.live_input == 1);
        CHECK(game.updates == 0);

        unpin_now(mgr);
        CHECK(console.exits == 1);
        CHECK(game.resumes == 1);

        frame(mgr, live);
        CHECK(game.updates == 1);
        CHECK(game.live_input == 1);
        mgr.finish();
    }

    TEST_CASE("pinning replaces the pinned scene") {
        probe_counts game;
        probe_counts first;
        probe_counts second;
        strings drawn;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pin replaces");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live, &drawn, "game"));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, first, &live, &drawn, "first"));
        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, second, &live, &drawn, "second"));

        CHECK(first.enters == 1);
        CHECK(first.exits == 1);
        CHECK(second.enters == 1);
        mgr.render();
        CHECK(drawn == strings{"game", "second"});
        mgr.finish();
    }

    TEST_CASE("pinning a pausing scene in place of another tells the scenes below nothing") {
        // They are paused before and after: no on_resume, then on_pause, in between (R29).
        strings log;
        neutrino::test::test_application app("scenes_manager pin in place");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <logging_scene>(both, log, "game"));
        pin_now(mgr, std::make_unique <logging_scene>(scene_flags::pauses_below, log, "first"));
        log.clear();
        pin_now(mgr, std::make_unique <logging_scene>(scene_flags::pauses_below, log, "second"));
        CHECK(log == strings{"first:exit", "second:enter"});
        mgr.finish();
    }

    TEST_CASE("unpinning with nothing pinned is a no-op") {
        probe_counts game;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager unpin nothing");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));

        CHECK_NOTHROW(unpin_now(mgr));
        CHECK(game.exits == 0);
        CHECK_FALSE(mgr.empty());
        mgr.finish();
    }

    TEST_CASE("resize notices reach the active scene and the pinned scene") {
        probe_counts game;
        probe_counts menu;
        probe_counts fps;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager pinned resize");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, game, &live));
        CHECK(game.resizes == 1);

        pin_now(mgr, std::make_unique <flagged_scene>(scene_flags::passes_input, fps, &live));
        CHECK(fps.resizes == 1);
        CHECK(game.resizes == 1);

        push_now(mgr, std::make_unique <flagged_scene>(scene_flags::none, menu, &live));
        CHECK(menu.resizes == 1); // sized when it becomes active, though the pinned scene is on top
        CHECK(fps.resizes == 1);

        mgr.notify_resize(dim{320, 200});
        CHECK(menu.resizes == 2);
        CHECK(fps.resizes == 2);
        CHECK(game.resizes == 1);

        pop_now(mgr);
        CHECK(game.resizes == 2); // active again
        CHECK(fps.resizes == 2);
        mgr.finish();
    }

    TEST_CASE("finish exits the pinned scene first and clears the slot") {
        std::vector <int> exited;
        probe_counts again;
        const input_snapshot live{};
        neutrino::test::test_application app("scenes_manager finish with a pin");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <recording_scene>(exited, 0, /*throw=*/false));
        pin_now(mgr, std::make_unique <recording_scene>(exited, 1, /*throw=*/false));

        mgr.finish();
        CHECK(exited == std::vector <int>{1, 0});
        CHECK(mgr.empty());

        // Nothing stays pinned: a pushed scene is the top again and pop removes it.
        mgr.push_scene_sync(std::make_unique <flagged_scene>(both, again, &live));
        CHECK_NOTHROW(pop_now(mgr));
        CHECK(again.exits == 1);
        CHECK(mgr.empty());
    }

    TEST_CASE("pushing and popping under a pausing pinned scene keeps on_pause / on_resume balanced") {
        strings log;
        neutrino::test::test_application app("scenes_manager balance under a pin");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <logging_scene>(both, log, "game"));
        pin_now(mgr, std::make_unique <logging_scene>(scene_flags::pauses_below, log, "console"));
        push_now(mgr, std::make_unique <logging_scene>(scene_flags::pauses_below, log, "menu"));
        pop_now(mgr);
        unpin_now(mgr);
        // The menu enters paused, so it is told right after on_enter; the game, paused already,
        // is told nothing until the pinned scene goes.
        CHECK(log == strings{"game:enter", "game:pause", "console:enter", "menu:enter", "menu:pause",
                             "menu:exit", "console:exit", "game:resume"});
        mgr.finish();
    }
}

// R57: a scene that throws ends the application. The exception leaves the application's frame or
// event, which sdlpp's entry points turn into SDL_APP_FAILURE; SDL then shuts it down in order.
TEST_SUITE("neutrino::scene a scene that throws ends the application") {
    TEST_CASE("a throw in fixed_update, render or handle_event leaves the frame or the event") {
        probe_counts broken;
        neutrino::test::test_application app("a scene that throws");
        scenes_manager& mgr = empty_manager();
        SUBCASE("fixed_update") {
            mgr.push_scene_sync(std::make_unique <throwing_scene>(both, throwing_scene::where::update, broken));
            std::this_thread::sleep_for(std::chrono::milliseconds(30)); // at least one fixed step
            CHECK_THROWS_WITH(app.iterate(), doctest::Contains("broken update"));
        }
        SUBCASE("render") {
            mgr.push_scene_sync(std::make_unique <throwing_scene>(both, throwing_scene::where::render, broken));
            CHECK_THROWS_WITH(app.iterate(), doctest::Contains("broken render"));
        }
        SUBCASE("handle_event") {
            mgr.push_scene_sync(std::make_unique <throwing_scene>(both, throwing_scene::where::event, broken));
            SDL_Event ev{};
            ev.type = SDL_EVENT_KEY_DOWN;
            ev.key.scancode = SDL_SCANCODE_A;
            ev.key.down = true;
            CHECK_THROWS_WITH(app.feed(ev), doctest::Contains("broken event"));
        }
        CHECK(broken.exits == 0);  // still on the stack: nothing is dropped
        app.shutdown();
        CHECK(broken.exits == 1);  // the orderly shutdown exits it
    }
}

namespace {
    constexpr sim_duration one_step{1.0f / 120.0f};
    constexpr button_state pressed_held{.pressed = true, .released = false, .held = true};
    constexpr button_state held_only{.pressed = false, .released = false, .held = true};
    constexpr button_state released_now{.pressed = false, .released = true, .held = false};

    // Records the input of every fixed_update it gets.
    class seeing_scene : public base_scene {
        public:
            explicit seeing_scene(std::vector <input_snapshot>& seen, scene_flags flags = both)
                : m_seen(seen), m_flags(flags) {
            }

            [[nodiscard]] scene_flags flags() const override { return m_flags; }
            void fixed_update(sim_duration, const input_snapshot& in) override { m_seen.push_back(in); }
            void render() override {}

        private:
            std::vector <input_snapshot>& m_seen;
            scene_flags m_flags;
    };

    // A seeing_scene made at the same address every time: one made after another left the stack
    // is where that one was.
    class same_place_scene final : public seeing_scene {
        public:
            using seeing_scene::seeing_scene;

            static void* operator new(std::size_t size) {
                REQUIRE(size <= s_place.size());
                REQUIRE_FALSE(s_taken);
                s_taken = true;
                return s_place.data();
            }

            static void operator delete(void*) noexcept {
                s_taken = false;
            }

        private:
            alignas(std::max_align_t) static inline std::array <std::byte, 4096> s_place{};
            static inline bool s_taken = false;
    };

    [[nodiscard]] input_snapshot with_key(key k, button_state s) {
        input_snapshot in;
        in.set_key(k, s);
        return in;
    }

    [[nodiscard]] pointer_state pointer_at(float x, float y) {
        pointer_state p;
        p.window = window_pos{x, y};
        p.render = render_pos{x, y};
        p.on_screen = true;
        return p;
    }
}

// A display faster than the simulation has frames that run no fixed step. Their presses,
// releases and wheel turns reach the scenes at the next step that runs.
TEST_SUITE("neutrino::scene scenes_manager frames without a step") {
    TEST_CASE("a frame without a step keeps its edges for the next step, which sees them once") {
        std::vector <input_snapshot> seen;
        neutrino::test::test_application app("frames without a step: once");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(seen));

        mgr.keep_edges(with_key(key::b, pressed_held));
        CHECK(seen.empty());
        const input_snapshot holding = with_key(key::b, held_only);
        mgr.fixed_update(one_step, holding);   // the next frame's first step
        mgr.fixed_update(one_step, holding);   // its second
        mgr.fixed_update(one_step, holding);   // the frame after it
        REQUIRE(seen.size() == 3);
        CHECK(seen[0].pressed(key::b));
        CHECK(seen[0].held(key::b));
        CHECK_FALSE(seen[1].pressed(key::b));
        CHECK(seen[1].held(key::b));
        CHECK_FALSE(seen[2].pressed(key::b));
        mgr.finish();
    }

    TEST_CASE("the edges of frames without a step add up; held state, axes and the pointer are the step's") {
        std::vector <input_snapshot> seen;
        neutrino::test::test_application app("frames without a step: add up");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(seen));

        input_snapshot first = with_key(key::b, pressed_held);
        first.set_mouse(mouse_button::left, pressed_held);
        first.set_wheel(1);
        first.set_pointer(pointer_at(1, 1));
        first.set_gamepad_connected(0, true);
        first.set_gamepad_button(0, pad_button::south, pressed_held);
        first.set_gamepad_connected(1, true);
        first.set_gamepad_button(1, pad_button::south, pressed_held);
        mgr.keep_edges(first);

        input_snapshot second = with_key(key::b, released_now);
        second.set_mouse(mouse_button::left, held_only);
        second.set_wheel(2);
        second.set_gamepad_connected(0, true);
        second.set_gamepad_connected(1, true);
        mgr.keep_edges(second);

        input_snapshot step;                   // B up, the button held, pad 1 gone
        step.set_mouse(mouse_button::left, held_only);
        step.set_wheel(4);
        step.set_pointer(pointer_at(5, 5));
        step.set_gamepad_connected(0, true);
        step.set_gamepad_button(0, pad_button::south, held_only);
        step.set_gamepad_axis(0, pad_axis::leftx, 0.5f);
        mgr.fixed_update(one_step, step);

        REQUIRE(seen.size() == 1);
        const input_snapshot& got = seen[0];
        CHECK(got.pressed(key::b));            // pressed and released since, as a tap
        CHECK(got.released(key::b));
        CHECK_FALSE(got.held(key::b));
        CHECK(got.pressed(mouse_button::left));
        CHECK(got.held(mouse_button::left));
        CHECK(got.wheel() == 7);
        CHECK(got.pointer().render.x == doctest::Approx(5.0f));
        CHECK(got.gamepad_button_state(0, pad_button::south).pressed);
        CHECK(got.gamepad_button_state(0, pad_button::south).held);
        CHECK(got.gamepad_axis(0, pad_axis::leftx) == doctest::Approx(0.5f));
        CHECK_FALSE(got.gamepad_button_state(1, pad_button::south).pressed);   // disconnected
        CHECK(got.gamepad(1).pressed.none());
        mgr.finish();
    }

    TEST_CASE("a scene that input stops reaching loses what was kept for it") {
        std::vector <input_snapshot> game_seen;
        std::vector <input_snapshot> pause_seen;
        neutrino::test::test_application app("frames without a step: covered");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(game_seen));
        mgr.keep_edges(with_key(key::b, pressed_held));

        push_now(mgr, std::make_unique <seeing_scene>(pause_seen, scene_flags::pauses_below));
        SUBCASE("a frame without a step while it is covered") {
            mgr.keep_edges(input_snapshot{});
        }
        SUBCASE("a step while it is covered") {
            mgr.fixed_update(one_step, input_snapshot{});
            REQUIRE(pause_seen.size() == 1);
            CHECK_FALSE(pause_seen[0].pressed(key::b));   // it entered after the press
        }
        pop_now(mgr);
        mgr.fixed_update(one_step, input_snapshot{});
        REQUIRE(game_seen.size() == 1);
        CHECK_FALSE(game_seen[0].pressed(key::b));
        mgr.finish();
    }

    TEST_CASE("a scene updated under an overlay that passes no input gets nothing that was kept for it") {
        std::vector <input_snapshot> game_seen;
        std::vector <input_snapshot> spinner_seen;
        neutrino::test::test_application app("frames without a step: spinner");
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(game_seen));
        mgr.keep_edges(with_key(key::b, pressed_held));

        push_now(mgr, std::make_unique <seeing_scene>(spinner_seen, scene_flags::none));
        mgr.fixed_update(one_step, input_snapshot{});      // the game updates, with no input
        pop_now(mgr);
        mgr.fixed_update(one_step, input_snapshot{});
        REQUIRE(game_seen.size() == 2);
        CHECK_FALSE(game_seen[0].pressed(key::b));
        CHECK_FALSE(game_seen[1].pressed(key::b));
        REQUIRE(spinner_seen.size() == 1);
        CHECK_FALSE(spinner_seen[0].pressed(key::b));
        mgr.finish();
    }

    TEST_CASE("what was kept for a scene that left the stack does not reach one made at its address") {
        std::vector <input_snapshot> first_seen;
        std::vector <input_snapshot> next_seen;
        neutrino::test::test_application app("frames without a step: left");
        scenes_manager& mgr = empty_manager();
        auto first = std::make_unique <same_place_scene>(first_seen);
        const void* const place = first.get();
        mgr.push_scene_sync(std::move(first));
        mgr.keep_edges(with_key(key::b, pressed_held));
        pop_now(mgr);

        auto next = std::make_unique <same_place_scene>(next_seen);
        REQUIRE(static_cast <const void*>(next.get()) == place);
        mgr.push_scene_sync(std::move(next));
        mgr.fixed_update(one_step, input_snapshot{});
        REQUIRE(next_seen.size() == 1);
        CHECK_FALSE(next_seen[0].pressed(key::b));
        CHECK(first_seen.empty());
        mgr.finish();
    }

    TEST_CASE("the application keeps the edges of a frame that runs no step") {
        // A step of 0.4 s: a frame right after the start runs none, one 0.45 s later one.
        application_config cfg;
        cfg.title = "frames without a step: application";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = window_flags::hidden;
        cfg.fixed.period = sim_duration{0.4f};
        cfg.fixed.max_frame = sim_duration{1.0f};
        std::vector <input_snapshot> seen;
        neutrino::test::test_application app(cfg);
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(seen));

        SDL_Event down{};
        down.type = SDL_EVENT_KEY_DOWN;
        down.key.scancode = SDL_SCANCODE_B;
        down.key.down = true;
        app.feed(down);
        app.iterate();
        REQUIRE(seen.empty());                 // no step ran

        std::this_thread::sleep_for(std::chrono::milliseconds(450));
        app.iterate();
        REQUIRE(seen.size() == 1);
        CHECK(seen[0].pressed(key::b));
        CHECK(seen[0].held(key::b));
        mgr.finish();
    }

    TEST_CASE("an application run again owes its scenes no time from the run before") {
        // A step of 0.4 s. Each run has one frame of 0.25 s: neither runs a step, unless the
        // second inherits the first one's 0.25 s.
        application_config cfg;
        cfg.title = "frames without a step: a second run";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = window_flags::hidden;
        cfg.fixed.period = sim_duration{0.4f};
        cfg.fixed.max_frame = sim_duration{1.0f};
        std::vector <input_snapshot> first_seen;
        std::vector <input_snapshot> second_seen;
        neutrino::test::test_application app(cfg);

        empty_manager().push_scene_sync(std::make_unique <seeing_scene>(first_seen));
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        app.iterate();
        REQUIRE(first_seen.empty());           // no step ran

        app.restart();
        scenes_manager& mgr = empty_manager();
        mgr.push_scene_sync(std::make_unique <seeing_scene>(second_seen));
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        app.iterate();
        CHECK(second_seen.empty());
        mgr.finish();
    }
}
