//
// Tests for transitions (painter.md §2.19, render_model.md R61): the transition value, what
// draw() is given, the three stack calls with one; the old picture, on the window's pixel
// grid; draw_old in whole pixels; the held new scene; the updates on fixed steps; the drawing
// over the new scene; the end; a change while one runs; a change that leaves no scene; a
// reset that loses the old picture; a transition that throws. The tests use a transition
// that records its calls.
//
#include <doctest/doctest.h>

#include <cstdlib>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <sdlpp/events/events.hh>

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/scene/transition.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/texture/texture_pool_stats.hh>

#include "scene/scene_frame.hh"
#include "scene/scenes_manager.hh"
#include "services/service_access.hh"
#include "services/service_locator.hh"
#include "video/texture/texture_allocator.hh"
#include "test_application.hh"

using namespace neutrino;

namespace {
    constexpr color RED{255, 0, 0, 255};
    constexpr color GREEN{0, 255, 0, 255};
    constexpr color BLUE{0, 0, 255, 255};
    constexpr color YELLOW{255, 255, 0, 255};
    constexpr color BLACK{0, 0, 0, 255};
    constexpr auto both = scene_flags::hides_below | scene_flags::pauses_below;
    constexpr sim_duration step{1.0f / 60.0f};

    using log_t = std::vector <std::string>;

    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    // Delivers the queued changes as the main loop does: each event's exception is kept and
    // the first is thrown at the end.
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

    void key_event(scenes_manager& mgr) {
        SDL_Event raw{};
        raw.type = SDL_EVENT_KEY_DOWN;
        raw.key.scancode = SDL_SCANCODE_A;
        raw.key.down = true;
        mgr.handle_event(sdlpp::event(raw));
    }

    [[nodiscard]] input_snapshot key_pressed() {
        input_snapshot in;
        in.set_key(key::a, button_state{.pressed = true, .released = false, .held = true});
        return in;
    }

    [[nodiscard]] color pixel_of(const image& img, int x, int y) {
        const auto px = img.get_pixel(x, y);
        REQUIRE(px.has_value());
        return color{px->r, px->g, px->b, px->a};
    }

    [[nodiscard]] bool near(const color& a, const color& b, int tolerance = 2) {
        const auto off = [tolerance](std::uint8_t u, std::uint8_t v) { return std::abs(int{u} - int{v}) > tolerance; };
        return !off(a.r, b.r) && !off(a.g, b.g) && !off(a.b, b.b) && !off(a.a, b.a);
    }

    // A scene that fills the render area with its colour, or draws what the test says, and
    // logs its calls as "name:call".
    class color_scene : public base_scene {
        public:
            color_scene(log_t& log, std::string name, color c, scene_flags flags = both)
                : m_log(log), m_name(std::move(name)), m_color(c), m_flags(flags) {
            }

            [[nodiscard]] scene_flags flags() const override { return m_flags; }
            void on_enter() override { m_log.push_back(m_name + ":enter"); }
            void on_exit() override { m_log.push_back(m_name + ":exit"); }
            void on_pause() override { m_log.push_back(m_name + ":pause"); }
            void on_resume() override { m_log.push_back(m_name + ":resume"); }
            void fixed_update(sim_duration, const input_snapshot& in) override {
                m_log.push_back(m_name + ":update");
                if (in.key(key::a).pressed) {
                    m_log.push_back(m_name + ":key");
                }
            }
            void handle_event(const event& e) override {
                if (e.type() == sdlpp::event_type::key_down) { // not the window's own events
                    m_log.push_back(m_name + ":event");
                }
            }
            void render() override {
                ++renders;
                if (draw) {
                    draw();
                    return;
                }
                const dim size = render_size();
                draw_rect_fill(rect{0, 0, size.width, size.height}, m_color);
            }

            [[nodiscard]] layer_id add_layer(const layer_settings& s = {}) { return declare_layer(s); }
            void compose_with(compositor c) { set_compositor(std::move(c)); }

            std::function <void()> draw;
            int renders{0};
        private:
            log_t& m_log;
            std::string m_name;
            color m_color;
            scene_flags m_flags;
    };

    // What a recording transition saw.
    struct record {
        log_t* log{nullptr};
        int updates{0};
        int draws{0};
        /// finished() is true from this many updates on.
        int finish_after{1000};
        const texture* picture{nullptr};
        render_rect area{};
        painter_state state_in_draw{};
        /// What draw() does; unset: the old picture over the whole area.
        std::function <void(const transition_frame&)> paint;
        enum class fails { none, update, draw, finished } fail{fails::none};
    };

    // A transition that records its calls in a record the test owns.
    struct recording_transition {
        record* r;

        void update(sim_duration) {
            ++r->updates;
            if (r->log) {
                r->log->push_back("t:update");
            }
            if (r->fail == record::fails::update) {
                throw std::runtime_error("broken transition update");
            }
        }

        void draw(const transition_frame& f) const {
            ++r->draws;
            r->picture = &f.old_picture();
            r->area = f.area();
            r->state_in_draw = get_painter_state();
            if (r->fail == record::fails::draw) {
                throw std::runtime_error("broken transition draw");
            }
            if (r->paint) {
                r->paint(f);
            } else {
                f.draw_old(f.area(), f.area());
            }
        }

        [[nodiscard]] bool finished() const {
            if (r->fail == record::fails::finished) {
                throw std::runtime_error("broken transition finished");
            }
            return r->updates >= r->finish_after;
        }
    };

    // An application with an empty stack, drawn into its 100 × 100 window.
    struct fixture {
        test::test_application app{"transitions"};
        scenes_manager& mgr{empty_manager()};
        log_t log;

        ~fixture() {
            mgr.finish();
        }

        color_scene& first(std::string name, color c, scene_flags flags = both) {
            auto owned = std::make_unique <color_scene>(log, std::move(name), c, flags);
            color_scene& s = *owned;
            mgr.push_scene_sync(std::move(owned));
            return s;
        }

        static std::unique_ptr <color_scene> make(log_t& log, std::string name, color c, scene_flags flags = both) {
            return std::make_unique <color_scene>(log, std::move(name), c, flags);
        }

        // The log from now on.
        void clear_log() { log.clear(); }

        void steps(int n, const input_snapshot& in = {}) {
            for (int i = 0; i < n; ++i) {
                mgr.fixed_update(step, in);
            }
        }

        // The window as the scenes draw it now.
        [[nodiscard]] image shot() {
            return neutrino::screenshot();
        }
    };

    [[nodiscard]] std::size_t held_textures() {
        return texture_pool_stats().held;
    }

    // A pattern that changes every render unit: RED and BLUE unit cells, as a checkerboard.
    void checkerboard(dim units) {
        for (int y = 0; y < units.height; ++y) {
            for (int x = 0; x < units.width; ++x) {
                draw_rect_fill(rect{x, y, 1, 1}, (x + y) % 2 == 0 ? RED : BLUE);
            }
        }
    }

    // How many of the 100 × 100 window's pixels differ between @p a and @p b.
    [[nodiscard]] int differences(const image& a, const image& b) {
        int n = 0;
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 100; ++x) {
                n += pixel_of(a, x, y) != pixel_of(b, x, y) ? 1 : 0;
            }
        }
        return n;
    }

    // Puts the presentation back off when a test ends, however it ends.
    struct presentation_off {
        ~presentation_off() {
            (void) get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled);
        }
    };
}

TEST_SUITE("neutrino::scene transitions") {
    TEST_CASE("a transition holds any movable type with update, draw and finished, by value, move-only") {
        static_assert(transition_type <recording_transition>);
        static_assert(!transition_type <int>);
        static_assert(std::is_convertible_v <recording_transition, transition>);
        static_assert(!std::is_copy_constructible_v <transition>);
        static_assert(!std::is_copy_assignable_v <transition>);
        static_assert(std::is_nothrow_move_constructible_v <transition>);

        record r;
        r.finish_after = 2;
        transition t = recording_transition{&r};
        CHECK(static_cast <bool>(t));
        t.update(step);
        CHECK(r.updates == 1);
        CHECK_FALSE(t.finished());
        transition moved = std::move(t);
        CHECK_FALSE(static_cast <bool>(t));    // NOLINT(bugprone-use-after-move): it holds none
        moved.update(step);
        CHECK(moved.finished());
        CHECK_FALSE(static_cast <bool>(transition{}));
    }

    TEST_CASE("the stack calls refuse a transition that holds none") {
        fixture f;
        f.first("A", RED);
        transition empty;
        log_t other;
        CHECK_THROWS_WITH(neutrino::push_scene(fixture::make(other, "B", GREEN), std::move(empty)),
                          doctest::Contains("push_scene: the transition holds none"));
        CHECK_THROWS_WITH(neutrino::replace_scene(fixture::make(other, "B", GREEN), transition{}),
                          doctest::Contains("replace_scene: the transition holds none"));
        CHECK_THROWS_WITH(neutrino::pop_scene(transition{}), doctest::Contains("pop_scene: the transition holds none"));
        deliver(f.mgr);
        CHECK(f.log == log_t{"A:enter"});      // nothing was queued
    }

    TEST_CASE("each stack call takes one: the change is made at once, the new scene held under the old picture") {
        fixture f;
        record r;
        f.first("A", RED);
        color old = RED;                       // the window before the change
        SUBCASE("push_scene") {
            neutrino::push_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"A:enter", "A:pause", "B:enter", "B:pause"});
        }
        SUBCASE("replace_scene") {
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"A:enter", "A:exit", "B:enter", "B:pause"});
        }
        SUBCASE("pop_scene") {
            f.mgr.push_scene_sync(fixture::make(f.log, "B", GREEN));
            old = GREEN;
            f.clear_log();
            neutrino::pop_scene(recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:exit"});   // A stays paused
        }
        const image shot = f.shot();
        CHECK(r.draws == 1);
        // The old picture over the whole area: the window as it was.
        CHECK(pixel_of(shot, 50, 50) == old);
        CHECK(pixel_of(shot, 0, 0) == old);
        CHECK(pixel_of(shot, 99, 99) == old);
    }

    TEST_CASE("transition_frame: the area, a part in the old picture's pixels, a part drawn moved and tinted") {
        fixture f;
        record r;
        f.first("A", RED);
        SUBCASE("a part moved") {
            r.paint = [](const transition_frame& t) {
                t.draw_old(render_rect{0, 0, 50, 100}, render_rect{50, 0, 50, 100});
            };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image shot = f.shot();
            REQUIRE(r.picture != nullptr);
            CHECK(r.picture->size() == dim{100, 100});
            CHECK(r.area == render_rect{0, 0, 100, 100});
            CHECK(pixel_of(shot, 10, 50) == GREEN); // the new scene
            CHECK(pixel_of(shot, 49, 50) == GREEN);
            CHECK(pixel_of(shot, 50, 50) == RED);   // the old picture's left half, moved
            CHECK(pixel_of(shot, 99, 50) == RED);
        }
        SUBCASE("a part tinted") {
            r.paint = [](const transition_frame& t) {
                t.draw_old(t.area(), t.area(), color{255, 255, 255, 128});
            };
            neutrino::replace_scene(fixture::make(f.log, "B", BLUE), recording_transition{&r});
            deliver(f.mgr);
            const image shot = f.shot();
            CHECK(near(pixel_of(shot, 50, 50), color{128, 0, 127, 255}));
        }
    }

    TEST_CASE("transition_frame::pixels: the pixels whose centres are in a part, so parts that meet give pixel rectangles that meet") {
        fixture f;
        record r;
        rect left{};
        rect middle{};
        rect right{};
        rect whole{};
        rect inside{};
        f.first("A", RED);
        REQUIRE(get_renderer().set_logical_presentation(30, 30, sdlpp::logical_presentation::letterbox));
        r.paint = [&](const transition_frame& t) {
            left = t.pixels(render_rect{0, 0, 10, 10});
            middle = t.pixels(render_rect{10, 0, 10, 10});
            right = t.pixels(render_rect{20, 0, 10, 10});
            whole = t.pixels(t.area());
            inside = t.pixels(render_rect{1.5f, 3, 6, 0.3f});
        };
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        (void) f.shot();
        REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
        // 30 × 30 units on 100 × 100 pixels: 3⅓ pixels a unit.
        REQUIRE(r.picture != nullptr);
        CHECK(r.area == render_rect{0, 0, 30, 30});
        CHECK(r.picture->size() == dim{100, 100});
        CHECK(left == rect{0, 0, 33, 33});
        CHECK(middle == rect{33, 0, 34, 33});
        CHECK(right == rect{67, 0, 33, 33});
        CHECK(whole == rect{0, 0, 100, 100});
        CHECK(inside == rect{5, 10, 20, 1}); // 5 .. 25, 10 .. 11
    }

    TEST_CASE("the old picture is the window's last frame, the pinned scene excepted: its render area, opaque") {
        fixture f;
        record r;
        // 50 × 25 units letterboxed on 100 × 100: the render area is 100 × 50 at y 25.
        REQUIRE(get_renderer().set_logical_presentation(50, 25, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] {
            draw_rect_fill(rect{0, 0, 50, 25}, RED);
            draw_rect_fill(rect{0, 0, 10, 5}, BLUE);
        };
        auto overlay = fixture::make(f.log, "O", GREEN, scene_flags::none);
        overlay->draw = [] { draw_rect_fill(rect{20, 10, 5, 5}, GREEN); };
        f.mgr.push_scene_sync(std::move(overlay));
        auto pinned = fixture::make(f.log, "P", YELLOW, scene_flags::none);
        pinned->draw = [] { draw_rect_fill(rect{40, 0, 10, 25}, YELLOW); };
        neutrino::pin_scene(std::move(pinned));
        deliver(f.mgr);
        color rest = RED;                      // what A shows outside its blue corner
        SUBCASE("the scenes, the pinned one excepted") {
            neutrino::push_scene(fixture::make(f.log, "B", BLACK), recording_transition{&r});
        }
        SUBCASE("a scene that leaves pixels transparent: black, as in the window") {
            // Through its canvas, copied with none: the transparent pixels reach the target.
            detail::shortcuts().bottom_scene_into_target = false;
            a.draw = [] { draw_rect_fill(rect{0, 0, 10, 5}, BLUE); }; // the rest left transparent
            rest = BLACK;
            neutrino::push_scene(fixture::make(f.log, "B", BLACK), recording_transition{&r});
        }
        deliver(f.mgr);
        detail::shortcuts().bottom_scene_into_target = true;
        f.mgr.render();
        REQUIRE(get_renderer().set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled));
        REQUIRE(r.picture != nullptr);
        CHECK(r.picture->size() == dim{100, 50});
        const image picture = r.picture->to_image();
        CHECK(pixel_of(picture, 5, 5) == BLUE);            // units (2.5, 2.5)
        CHECK(pixel_of(picture, 44, 24) == GREEN);         // the overlay: units (22, 12)
        CHECK(pixel_of(picture, 85, 25) == rest);          // not the pinned scene: units (42.5, 12.5)
        CHECK(pixel_of(picture, 60, 40) == rest);          // opaque
        CHECK(pixel_of(picture, 99, 49) == rest);
    }

    TEST_CASE("the new scene is held: no fixed_update and no input until the transition ends, then on_resume") {
        fixture f;
        record r;
        r.log = &f.log;
        r.finish_after = 2;
        f.first("A", RED);
        neutrino::push_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        f.clear_log();
        key_event(f.mgr);                      // no events while held
        f.steps(1, key_pressed());
        CHECK(f.log == log_t{"t:update"});
        f.clear_log();
        f.steps(1, key_pressed());             // the transition ends: B is resumed, from the next step on
        CHECK(f.log == log_t{"t:update", "B:resume"});
        f.clear_log();
        key_event(f.mgr);
        f.steps(1, key_pressed());
        CHECK(f.log == log_t{"B:event", "B:update", "B:key"});
        CHECK(r.updates == 2);                 // ended: not updated again
    }

    TEST_CASE("under a held overlay the scenes below keep updating, without input") {
        fixture f;
        record r;
        r.log = &f.log;
        f.first("A", RED, scene_flags::passes_input);
        neutrino::push_scene(fixture::make(f.log, "B", GREEN, scene_flags::passes_input), recording_transition{&r});
        deliver(f.mgr);
        CHECK(f.log == log_t{"A:enter", "B:enter", "B:pause"}); // A is not paused by B
        f.clear_log();
        key_event(f.mgr);
        f.steps(1, key_pressed());
        CHECK(f.log == log_t{"t:update", "A:update"});           // no event, no key
    }

    TEST_CASE("a scene uncovered by a pop through a transition is held: it stays paused, or is paused") {
        fixture f;
        record r;
        r.finish_after = 1;
        f.first("A", RED);
        SUBCASE("paused by the scene popped: it stays paused") {
            f.mgr.push_scene_sync(fixture::make(f.log, "B", GREEN));
            f.clear_log();
            neutrino::pop_scene(recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:exit"});
        }
        SUBCASE("updated under an overlay popped: it is paused") {
            f.mgr.push_scene_sync(fixture::make(f.log, "B", GREEN, scene_flags::none));
            f.clear_log();
            neutrino::pop_scene(recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:exit", "A:pause"});
        }
        f.clear_log();
        f.steps(1);
        CHECK(f.log == log_t{"A:resume"});
        f.clear_log();
        f.steps(1);
        CHECK(f.log == log_t{"A:update"});
    }

    TEST_CASE("its time is the fixed steps, before the scenes'; a pausing pinned scene stops it") {
        fixture f;
        record r;
        r.log = &f.log;
        f.first("A", RED);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        f.mgr.render();
        f.mgr.render();
        CHECK(r.updates == 0);                 // frames are not steps
        CHECK(r.draws == 2);
        neutrino::pin_scene(fixture::make(f.log, "P", YELLOW, scene_flags::none));
        deliver(f.mgr);
        f.clear_log();
        f.steps(2);
        CHECK(f.log == log_t{"t:update", "P:update", "t:update", "P:update"});
        neutrino::pin_scene(fixture::make(f.log, "Q", YELLOW, scene_flags::pauses_below));
        deliver(f.mgr);
        CHECK(f.log.back() == "Q:enter");      // B is held: paused already, told nothing
        f.clear_log();
        f.steps(2);
        CHECK(f.log == log_t{"Q:update", "Q:update"});
        neutrino::unpin_scene();
        deliver(f.mgr);
        CHECK(f.log.back() == "Q:exit");       // B stays held: not resumed
        f.clear_log();
        f.steps(1);
        CHECK(f.log == log_t{"t:update"});
        CHECK(r.updates == 3);
    }

    TEST_CASE("a transition that ends under a pausing pinned scene leaves its scene paused until the stack runs") {
        fixture f;
        record r;
        r.finish_after = 1;
        f.first("A", RED);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        neutrino::pin_scene(fixture::make(f.log, "Q", YELLOW, scene_flags::pauses_below));
        deliver(f.mgr);
        // A change while it runs ends it: B under Q is not resumed.
        f.clear_log();
        neutrino::push_scene(fixture::make(f.log, "C", BLUE));
        deliver(f.mgr);
        CHECK(f.log == log_t{"C:enter", "C:pause"});
        f.clear_log();
        neutrino::unpin_scene();
        deliver(f.mgr);
        CHECK(f.log == log_t{"Q:exit", "C:resume"});
    }

    TEST_CASE("it draws over the new scene, with the default painter state, before the scenes above and the pinned one") {
        fixture f;
        record r;
        // The old picture's left half, where it was, at half opacity: blended over the new
        // scene, as the default painter state draws.
        r.paint = [](const transition_frame& t) {
            t.draw_old(render_rect{0, 0, 50, 100}, render_rect{0, 0, 50, 100}, color{255, 255, 255, 128});
        };
        auto& shortcuts = detail::shortcuts();
        const detail::render_shortcuts kept = shortcuts;
        f.first("A", RED);
        auto b = fixture::make(f.log, "B", GREEN);
        color_scene& next = *b;
        // The state B leaves set does not reach the transition.
        const auto green_with_state = [] {
            set_draw_color(BLUE);
            set_draw_blend_mode(blend_mode::none);
            draw_rect_fill(rect{0, 0, 100, 100}, GREEN);
        };
        next.draw = green_with_state;
        SUBCASE("drawn straight into the window (R44)") {
        }
        SUBCASE("onto its canvas") {
            shortcuts.bottom_scene_into_target = false;
        }
        SUBCASE("with layers, combined onto its canvas") {
            const layer_id id = next.add_layer();
            next.draw = [id, green_with_state] {
                push_layer(id);
                green_with_state();
                pop_layer();
            };
        }
        SUBCASE("with layers and a compositor of its own") {
            const layer_id id = next.add_layer();
            next.draw = [id, green_with_state] {
                push_layer(id);
                green_with_state();
                pop_layer();
            };
            next.compose_with([id](composition& c) { c.draw_layer(id); });
        }
        neutrino::replace_scene(std::move(b), recording_transition{&r});
        deliver(f.mgr);
        // A pinned scene above: drawn over the transition.
        auto pinned = fixture::make(f.log, "P", YELLOW, scene_flags::none);
        pinned->draw = [] { draw_rect_fill(rect{0, 0, 10, 10}, YELLOW); };
        neutrino::pin_scene(std::move(pinned));
        deliver(f.mgr);
        const image shot = f.shot();
        shortcuts = kept;
        CHECK(pixel_of(shot, 5, 5) == YELLOW);
        CHECK(near(pixel_of(shot, 20, 50), color{128, 127, 0, 255}));
        CHECK(near(pixel_of(shot, 49, 99), color{128, 127, 0, 255}));
        CHECK(pixel_of(shot, 50, 50) == GREEN);
        CHECK(pixel_of(shot, 99, 0) == GREEN);
        CHECK(r.state_in_draw.blend == blend_mode::blend);
        CHECK(r.state_in_draw.draw_color == painter_state{}.draw_color);
        CHECK_FALSE(r.state_in_draw.clip.has_value());
    }

    TEST_CASE("over a new overlay it draws onto the overlay's picture, which the scenes below show through") {
        fixture f;
        record r;
        r.paint = [](const transition_frame& t) {
            t.draw_old(render_rect{0, 0, 50, 100}, render_rect{0, 0, 50, 100});
        };
        color_scene& a = f.first("A", RED);
        auto overlay = fixture::make(f.log, "O", GREEN, scene_flags::none);
        overlay->draw = [] { draw_rect_fill(rect{50, 0, 25, 100}, GREEN); };
        neutrino::push_scene(std::move(overlay), recording_transition{&r});
        deliver(f.mgr);
        a.draw = [] { draw_rect_fill(rect{0, 0, 100, 100}, BLUE); }; // A now
        const image shot = f.shot();
        CHECK(pixel_of(shot, 10, 50) == RED);  // the old picture
        CHECK(pixel_of(shot, 60, 50) == GREEN); // the overlay
        CHECK(pixel_of(shot, 90, 50) == BLUE); // A, through the overlay
    }

    TEST_CASE("a transition that leaves a push_state() fails, naming it") {
        fixture f;
        record r;
        r.paint = [](const transition_frame&) { push_state(); };
        f.first("A", RED);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("the transition"));
    }

    TEST_CASE("the end: the old picture goes back to the pool, and nothing is drawn over the scene") {
        fixture f;
        record r;
        r.finish_after = 2;
        f.first("A", RED);
        f.mgr.render();
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        f.mgr.render();
        const std::size_t running = held_textures();
        f.steps(1);
        CHECK(held_textures() == running);
        f.steps(1);
        CHECK(held_textures() == running - 1); // the old picture
        const int draws = r.draws;
        const image shot = f.shot();
        CHECK(r.draws == draws);
        CHECK(pixel_of(shot, 50, 50) == GREEN);
    }

    TEST_CASE("a change while one runs ends it first; its old picture shows the running one drawn") {
        fixture f;
        record first;
        record second;
        first.log = &f.log;
        f.first("A", RED);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&first});
        deliver(f.mgr);
        f.mgr.render();
        const std::size_t running = held_textures();
        f.clear_log();
        SUBCASE("with a transition of its own") {
            neutrino::replace_scene(fixture::make(f.log, "C", BLUE), recording_transition{&second});
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:resume", "B:exit", "C:enter", "C:pause"});
            f.mgr.render();
            REQUIRE(second.picture != nullptr);
            // The screen showed A's picture over B: so does the old picture.
            CHECK(pixel_of(second.picture->to_image(), 50, 50) == RED);
            CHECK(held_textures() == running); // the first picture went back
            f.clear_log();
            f.steps(1);
            CHECK(f.log == log_t{});           // C held, the first transition gone
            CHECK(first.updates == 0);
            CHECK(second.updates == 1);
        }
        SUBCASE("without one") {
            neutrino::replace_scene(fixture::make(f.log, "C", BLUE));
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:resume", "B:exit", "C:enter"});
            CHECK(held_textures() == running - 1);
            f.clear_log();
            f.steps(1);
            CHECK(f.log == log_t{"C:update"});
            CHECK(pixel_of(f.shot(), 50, 50) == BLUE);
        }
        SUBCASE("pinning and unpinning do not end it") {
            neutrino::pin_scene(fixture::make(f.log, "P", YELLOW, scene_flags::none));
            deliver(f.mgr);
            neutrino::unpin_scene();
            deliver(f.mgr);
            CHECK(f.log == log_t{"P:enter", "P:exit"});
            f.clear_log();
            f.steps(1);
            CHECK(f.log == log_t{"t:update"});
        }
    }

    TEST_CASE("a change that leaves no scene drops its transition") {
        fixture f;
        record r;
        color_scene& a = f.first("A", RED);
        f.mgr.render();
        const std::size_t before = held_textures();
        SUBCASE("none running") {
            const int renders = a.renders;
            neutrino::pop_scene(recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"A:enter", "A:exit"});
            CHECK(a.renders == renders);       // no old picture is drawn for it
        }
        SUBCASE("one running, which ends first") {
            record running;
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&running});
            deliver(f.mgr);
            f.clear_log();
            neutrino::pop_scene(recording_transition{&r});
            deliver(f.mgr);
            CHECK(f.log == log_t{"B:resume", "B:exit"});
        }
        CHECK(f.mgr.empty());
        CHECK(held_textures() <= before);
        f.steps(1);
        f.mgr.render();
        CHECK(r.updates == 0);
        CHECK(r.draws == 0);
    }

    TEST_CASE("with only the pinned scene left, a pop through a transition is still an error") {
        fixture f;
        record r;
        neutrino::pin_scene(fixture::make(f.log, "P", YELLOW, scene_flags::none));
        deliver(f.mgr);
        neutrino::pop_scene(recording_transition{&r});
        CHECK_THROWS_WITH(deliver(f.mgr), doctest::Contains("pop_scene: the stack has no scene to pop"));
    }

    TEST_CASE("an old picture that cannot be made: the change is made without its transition") {
        fixture f;
        record r;
        f.first("A", RED);
        detail::texture_allocator& pool = require_texture_allocator();
        pool.refuse_textures(true);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        pool.refuse_textures(false);
        CHECK(f.log == log_t{"A:enter", "A:exit", "B:enter"}); // not held
        f.clear_log();
        f.steps(1);
        f.mgr.render();
        CHECK(f.log == log_t{"B:update"});
        CHECK(r.updates == 0);
        CHECK(r.draws == 0);
    }

    TEST_CASE("a transition that throws ends the application (R57): the exception leaves the step or the frame") {
        fixture f;
        record r;
        f.first("A", RED);
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        SUBCASE("update") {
            r.fail = record::fails::update;
            CHECK_THROWS_WITH(f.mgr.fixed_update(step, {}), doctest::Contains("broken transition update"));
        }
        SUBCASE("finished") {
            r.fail = record::fails::finished;
            CHECK_THROWS_WITH(f.mgr.fixed_update(step, {}), doctest::Contains("broken transition finished"));
        }
        SUBCASE("draw") {
            r.fail = record::fails::draw;
            CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("broken transition draw"));
            CHECK_FALSE(detail::scene_frame::rendering()); // the frame ended
        }
        SUBCASE("through the application") {
            r.fail = record::fails::draw;
            CHECK_THROWS_WITH(f.app.iterate(), doctest::Contains("broken transition draw"));
        }
    }

    TEST_CASE("finish() drops a running transition and its old picture; queued ones are dropped too") {
        // A transition that shares a token: the token's use count counts the live ones.
        struct counted {
            std::shared_ptr <int> token;
            void update(sim_duration) {}
            void draw(const transition_frame&) const {}
            [[nodiscard]] bool finished() const { return false; }
        };
        const auto token = std::make_shared <int>(0);
        fixture f;
        f.first("A", RED);
        f.mgr.render();
        const std::size_t before = held_textures();
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), counted{token});
        deliver(f.mgr);
        neutrino::pop_scene(counted{token});
        neutrino::push_scene(fixture::make(f.log, "C", BLUE), counted{token});
        CHECK(token.use_count() == 4);         // one running, two queued
        f.mgr.finish();
        CHECK(f.mgr.empty());
        CHECK(token.use_count() == 1);
        CHECK(held_textures() <= before);      // the old picture went back
        CHECK(f.log == log_t{"A:enter", "A:exit", "B:enter", "B:pause", "B:exit"});
    }

    TEST_CASE("draw_old: a part with no area draws nothing; a part not inside the old picture fails") {
        fixture f;
        record r;
        f.first("A", RED);
        r.paint = [](const transition_frame& t) {
            t.draw_old(render_rect{0, 0, 100, 100}, render_rect{0, 0, 100, 100}, BLUE); // all blue
        };
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        SUBCASE("no area: nothing") {
            for (const render_rect part : {render_rect{0, 0, 0, 100}, render_rect{10, 10, 100, 0},
                                           render_rect{10, 10, -5, 10}, render_rect{200, 0, 0, 10}}) {
                CAPTURE(part.x);
                CAPTURE(part.w);
                r.paint = [part](const transition_frame& t) { t.draw_old(part, t.area()); };
                const image shot = f.shot();
                CHECK(pixel_of(shot, 50, 50) == GREEN);
            }
        }
        SUBCASE("no pixel there: nothing at its own size; stretched, the pixels under its destination") {
            // 0.4 units holds no pixel centre: moved as it is, it has no pixel to move;
            // stretched over the area, every pixel there shows the old pixel under it.
            const render_rect thin{10, 10, 0.4f, 10};
            r.paint = [thin](const transition_frame& t) { t.draw_old(thin, render_rect{50, 50, 0.4f, 10}); };
            CHECK(pixel_of(f.shot(), 50, 55) == GREEN);
            r.paint = [thin](const transition_frame& t) { t.draw_old(thin, t.area()); };
            const image shot = f.shot();
            CHECK(pixel_of(shot, 0, 0) == RED);
            CHECK(pixel_of(shot, 50, 50) == RED);
            CHECK(pixel_of(shot, 99, 99) == RED);
        }
        SUBCASE("less than half a pixel outside: on the edge") {
            r.paint = [](const transition_frame& t) {
                t.draw_old(render_rect{-0.4f, 0, 100.8f, 100.4f}, t.area());
            };
            const image shot = f.shot();
            CHECK(pixel_of(shot, 50, 50) == RED);
            CHECK(pixel_of(shot, 99, 99) == RED);
        }
        SUBCASE("outside: refused") {
            for (const render_rect part : {render_rect{-1, 0, 10, 10}, render_rect{0, -1, 10, 10},
                                           render_rect{95, 0, 10, 10}, render_rect{0, 95, 10, 10},
                                           render_rect{0, 0, 101, 100}}) {
                CAPTURE(part.x);
                CAPTURE(part.y);
                CAPTURE(part.w);
                r.paint = [part](const transition_frame& t) { t.draw_old(part, t.area()); };
                CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("draw_old: the part"));
            }
        }
        SUBCASE("not finite: refused") {
            const float nan = std::numeric_limits <float>::quiet_NaN();
            const float inf = std::numeric_limits <float>::infinity();
            for (const render_rect part : {render_rect{nan, 0, 10, 10}, render_rect{0, 0, inf, 10},
                                           render_rect{0, 0, 10, nan}}) {
                r.paint = [part](const transition_frame& t) { t.draw_old(part, t.area()); };
                CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("draw_old: the part is not finite"));
            }
        }
        SUBCASE("far outside: refused, not wrapped") {
            for (const render_rect part : {render_rect{0, 0, 3e9f, 10}, render_rect{0, 0, 1e30f, 10},
                                           render_rect{-3e9f, 0, 10, 10}, render_rect{0, -1e30f, 10, 1e30f}}) {
                CAPTURE(part.x);
                CAPTURE(part.y);
                CAPTURE(part.w);
                r.paint = [part](const transition_frame& t) { t.draw_old(part, t.area()); };
                CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("draw_old: the part"));
            }
            rect px{};
            r.paint = [&px](const transition_frame& t) { px = t.pixels(render_rect{0, 0, 3e9f, 10}); };
            (void) f.shot();
            CHECK(px == rect{0, 0, std::numeric_limits <int>::max(), 10}); // cut, not wrapped
        }
    }

    TEST_CASE("the old picture lies on the window's pixels: drawn whole where it was, it is the window's last frame") {
        // The render area can start inside a pixel, at x.5: SDL centres it. The old picture
        // holds the pixels whose centres are in it, so it is the same on every renderer.
        fixture f;
        record r;
        const presentation_off restore;
        int lw = 0;
        int lh = 0;
        sdlpp::logical_presentation mode = sdlpp::logical_presentation::letterbox;
        SUBCASE("letterbox, a whole pixel in") { lw = 50; lh = 25; }
        SUBCASE("letterbox, half a pixel in: y 24.5") { lw = 100; lh = 51; }
        SUBCASE("letterbox, half a pixel in: x 24.5") { lw = 51; lh = 100; }
        SUBCASE("integer scale, half a pixel in: 0.5, 0.5") { lw = 33; lh = 33; mode = sdlpp::logical_presentation::integer_scale; }
        SUBCASE("integer scale larger than the window: x -0.5") { lw = 101; lh = 100; mode = sdlpp::logical_presentation::integer_scale; }
        SUBCASE("overscan: x -50") { lw = 200; lh = 100; mode = sdlpp::logical_presentation::overscan; }
        SUBCASE("overscan: x -0.5") { lw = 101; lh = 100; mode = sdlpp::logical_presentation::overscan; }
        SUBCASE("overscan: y -0.5") { lw = 100; lh = 101; mode = sdlpp::logical_presentation::overscan; }
        SUBCASE("overscan: x -1.5") { lw = 103; lh = 100; mode = sdlpp::logical_presentation::overscan; }
        SUBCASE("stretch") { lw = 30; lh = 40; mode = sdlpp::logical_presentation::stretch; }
        CAPTURE(lw);
        CAPTURE(lh);
        REQUIRE(get_renderer().set_logical_presentation(lw, lh, mode));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        const image after = f.shot();
        REQUIRE(r.draws >= 1);
        CHECK(differences(before, after) == 0);
    }

    TEST_CASE("draw_old keeps to the render area, as every draw does: nothing in the bars") {
        // 51 × 100 units letterboxed on 100 × 100: the render area is the pixels 24 .. 74.
        // The whole old picture moved 10 units right lands on 34 .. 84; the pixels past 74 are
        // the bar's, and stay black.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        SUBCASE("at its own size") {
            r.paint = [](const transition_frame& t) {
                t.draw_old(t.area(), render_rect{10, 0, 51, 100});
            };
        }
        SUBCASE("stretched") {
            r.paint = [](const transition_frame& t) {
                t.draw_old(t.area(), render_rect{10, -20, 60, 140});
            };
        }
        SUBCASE("under a clip of the painter's that reaches into the bars") {
            r.paint = [](const transition_frame& t) {
                painter_state s;
                s.clip = rect{-30, 0, 200, 100};   // pixels -5.5 .. 194.5
                const auto clipped = scoped_state(s);
                t.draw_old(t.area(), render_rect{10, 0, 51, 100});
            };
        }
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        const image after = f.shot();
        for (int y = 0; y < 100; ++y) {
            for (int x : {0, 23, 75, 80, 84, 99}) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(pixel_of(after, x, y) == pixel_of(before, x, y));
            }
        }
        CHECK(pixel_of(after, 74, 50) != GREEN);  // the picture reaches the area's last pixel
        CHECK(pixel_of(after, 24, 50) == GREEN);  // the new scene where it moved from
    }

    TEST_CASE("draw_old draws none of what the window did not show: the new scene shows there") {
        // 200 × 100 units overscanned on 100 × 100, a pixel a unit: the render area is the
        // pixels -50 .. 150, of which the window showed 0 .. 100. The whole old picture moved
        // 60 units right brings the part off the window's left edge, its pixels -50 .. 0, onto
        // 10 .. 60: it holds nothing, and the new scene shows there.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(200, 100, sdlpp::logical_presentation::overscan));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        SUBCASE("at its own size") {
            r.paint = [](const transition_frame& t) { t.draw_old(t.area(), render_rect{60, 0, 200, 100}); };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image after = f.shot();
            for (int y = 0; y < 100; y += 9) {
                for (int x = 0; x < 100; ++x) {
                    CAPTURE(x);
                    CAPTURE(y);
                    CHECK(pixel_of(after, x, y) == (x < 60 ? GREEN : pixel_of(before, x - 60, y)));
                }
            }
        }
        SUBCASE("stretched across: the pixels whose centres take a pixel off the window show the new scene") {
            // 220 units from 60: pixel q's centre takes the old pixel -50 + (q + 0.5 - 10) / 1.1,
            // off the window up to q = 64.
            r.paint = [](const transition_frame& t) { t.draw_old(t.area(), render_rect{60, 0, 220, 100}); };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image after = f.shot();
            for (int y = 0; y < 100; y += 9) {
                for (int x = 0; x < 100; ++x) {
                    CAPTURE(x);
                    CAPTURE(y);
                    const color got = pixel_of(after, x, y);
                    if (x < 65) {
                        CHECK(got == GREEN);
                    } else {
                        CHECK((got == RED || got == BLUE));  // the window's pixels, none black
                    }
                }
            }
        }
    }

    TEST_CASE("draw_old: an edge an ulp outside an area edge that lies on a pixel centre takes no pixel outside") {
        // 51 × 100 units letterboxed on 100 × 100: the area's right edge is at pixel 75.5,
        // the centre of the bar's first pixel. 0.3 + 50.7 in floats ends an ulp past 51.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        rect px{};
        r.paint = [&px](const transition_frame& t) {
            const render_rect part{0.3f, 0, 50.7f, 100};
            REQUIRE(static_cast <double>(part.x) + part.w > 51.0);
            px = t.pixels(part);
            t.draw_old(part, part);
        };
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        const image after = f.shot();
        CHECK(px == rect{1, 0, 50, 100});         // the picture's pixels 1 .. 50: window 25 .. 74
        CHECK(pixel_of(after, 74, 50) == pixel_of(before, 74, 50));
        CHECK(pixel_of(after, 75, 50) == pixel_of(before, 75, 50));
        SUBCASE("half a pixel or more outside: refused") {
            r.paint = [](const transition_frame& t) { t.draw_old(render_rect{0, 0, 51.5f, 100}, t.area()); };
            CHECK_THROWS_WITH(f.mgr.render(), doctest::Contains("draw_old: the part"));
        }
    }

    TEST_CASE("draw_old stretched after the render size changes: parts narrower than a pixel of the old picture still meet") {
        // The old picture is taken 51 pixels wide; the render area then stretches over the
        // whole window, about 1.96 pixels a unit. 160 parts of 51/160 units, each drawn where
        // it was: most hold no pixel of the old picture, yet every window pixel shows the old
        // pixel under its centre.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        r.paint = [](const transition_frame& t) {
            float left = 0.0f;
            for (int i = 0; i < 160; ++i) {
                const auto right = i == 159 ? 51.0f : static_cast <float>(51.0 * (i + 1) / 160.0);
                const render_rect part{left, 0, right - left, 100};
                t.draw_old(part, part);
                left = right;
            }
        };
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::stretch));
        const image after = f.shot();
        int gaps = 0;
        for (int x = 0; x < 100; ++x) {
            gaps += pixel_of(after, x, 50) == GREEN ? 1 : 0;
        }
        CHECK(gaps == 0);
        // A window pixel's centre, x + 0.5, is unit (x + 0.5) × 51 / 100, the old picture's
        // pixel 24 + that, away from the parts' edges.
        for (int x : {1, 10, 33, 50, 77, 98}) {
            CAPTURE(x);
            const auto old = static_cast <int>(std::floor(24.5 + (x + 0.5) * 51.0 / 100.0));
            CHECK(pixel_of(after, x, 50) == pixel_of(before, old, 50));
        }
    }

    TEST_CASE("draw_old in whole pixels: a part moved keeps its pixels; one stretched covers those whose centres are in dst") {
        // 51 × 100 units letterboxed on 100 × 100: a pixel a unit, the render area at x 24.5.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        SUBCASE("moved by a fraction: by whole pixels, unscaled") {
            // 20.5 units from x 24.5 hold the 21 pixels 24 .. 44; moved by 1.3 they land a
            // pixel over, on 25 .. 45, as they are: not squeezed onto the 20 pixels 26 .. 45
            // whose centres are there.
            r.paint = [](const transition_frame& t) {
                t.draw_old(render_rect{0, 0, 20.5f, 10}, render_rect{1.3f, 0, 20.5f, 10});
            };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image after = f.shot();
            int moved = 0;
            for (int y = 0; y < 10; ++y) {
                for (int x = 24; x <= 44; ++x) {
                    moved += pixel_of(after, x + 1, y) == pixel_of(before, x, y) ? 1 : 0;
                }
            }
            CHECK(moved == 21 * 10);
            CHECK(pixel_of(after, 24, 5) == GREEN);
            CHECK(pixel_of(after, 46, 5) == GREEN);
        }
        SUBCASE("stretched: the pixels whose centres are in dst") {
            // dst x 0 .. 25.5 units is 24.5 .. 50 pixels: 24 .. 49; y 0 .. 50: 0 .. 49.
            r.paint = [](const transition_frame& t) {
                t.draw_old(t.area(), render_rect{0, 0, 25.5f, 50});
            };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image after = f.shot();
            CHECK(pixel_of(after, 24, 10) != GREEN);
            CHECK(pixel_of(after, 49, 10) != GREEN);
            CHECK(pixel_of(after, 49, 49) != GREEN);
            CHECK(pixel_of(after, 50, 10) == GREEN);
            CHECK(pixel_of(after, 30, 50) == GREEN);
        }
        SUBCASE("with the painter's clip") {
            r.paint = [](const transition_frame& t) {
                painter_state s;
                s.clip = rect{0, 0, 10, 10};   // pixels 24 .. 33, 0 .. 9
                const auto clipped = scoped_state(s);
                t.draw_old(t.area(), t.area());
            };
            neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
            deliver(f.mgr);
            const image after = f.shot();
            CHECK(pixel_of(after, 24, 0) == pixel_of(before, 24, 0));
            CHECK(pixel_of(after, 33, 9) == pixel_of(before, 33, 9));
            CHECK(pixel_of(after, 34, 5) == GREEN);
            CHECK(pixel_of(after, 30, 10) == GREEN);
        }
    }

    TEST_CASE("draw_old in whole pixels: a part moved down keeps its pixels") {
        // 100 × 51 units letterboxed on 100 × 100: a pixel a unit, the render area at y 24.5.
        // 20.5 units from y 24.5 hold the 21 rows 24 .. 44; moved down by 1.3 they land on
        // 25 .. 45 as they are.
        fixture f;
        record r;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(100, 51, sdlpp::logical_presentation::letterbox));
        color_scene& a = f.first("A", RED);
        a.draw = [] { checkerboard(render_size()); };
        f.mgr.render();
        const image before = f.shot();
        r.paint = [](const transition_frame& t) {
            t.draw_old(render_rect{0, 0, 10, 20.5f}, render_rect{0, 1.3f, 10, 20.5f});
        };
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        const image after = f.shot();
        int moved = 0;
        for (int y = 24; y <= 44; ++y) {
            for (int x = 0; x < 10; ++x) {
                moved += pixel_of(after, x, y + 1) == pixel_of(before, x, y) ? 1 : 0;
            }
        }
        CHECK(moved == 10 * 21);
        CHECK(pixel_of(after, 5, 24) == GREEN);
        CHECK(pixel_of(after, 5, 46) == GREEN);
    }

    TEST_CASE("the old picture carries no colour or alpha of a texture's last owner") {
        fixture f;
        record r;
        f.first("A", RED);
        f.mgr.render();
        {
            // Two pooled textures of the window's size, left faded and tinted: the shot and
            // the old picture take them.
            detail::texture_allocator& pool = require_texture_allocator();
            detail::texture_handle one = pool.acquire({dim{100, 100}, colors::black});
            detail::texture_handle two = pool.acquire({dim{100, 100}, colors::black});
            REQUIRE(one);
            REQUIRE(two);
            for (detail::texture_handle* h : {&one, &two}) {
                REQUIRE(h->get().native().set_alpha_mod(10));
                REQUIRE(h->get().native().set_color_mod(color{0, 0, 255, 255}));
            }
        }
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        CHECK(pixel_of(f.shot(), 50, 50) == RED);
    }

    TEST_CASE("a reset that loses the old picture: nothing is drawn over the scene, and the transition ends at the next step") {
        fixture f;
        record r;
        r.log = &f.log;
        f.first("A", RED);
        f.mgr.render();
        neutrino::replace_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        CHECK(pixel_of(f.shot(), 50, 50) == RED);
        const std::size_t running = held_textures();
        detail::texture_allocator& pool = require_texture_allocator();
        SUBCASE("a targets reset clears it") {
            pool.on_targets_reset();
        }
        SUBCASE("a device reset makes it again, cleared") {
            pool.on_device_reset();
        }
        SUBCASE("a device reset cannot make it again") {
            pool.refuse_textures(true);
            pool.on_device_reset();
            pool.refuse_textures(false);
        }
        const int draws = r.draws;
        const image shot = f.shot();
        CHECK(r.draws == draws);
        CHECK(pixel_of(shot, 50, 50) == GREEN);
        f.clear_log();
        f.steps(1);
        CHECK(f.log == log_t{"B:resume"});     // ended, not updated; B is updated from the next step
        CHECK(held_textures() == running - 1); // the old picture
        f.clear_log();
        f.steps(1);
        CHECK(f.log == log_t{"B:update"});
        CHECK(r.updates == 0);
    }

    TEST_CASE("of two changes in one event pump, the second's old picture is the stack the first left") {
        fixture f;
        record r;
        f.first("A", RED);
        f.mgr.render();                        // the window shows A
        neutrino::pop_scene();
        neutrino::push_scene(fixture::make(f.log, "B", GREEN), recording_transition{&r});
        deliver(f.mgr);
        f.mgr.render();
        REQUIRE(r.picture != nullptr);
        CHECK(pixel_of(r.picture->to_image(), 50, 50) == BLACK); // no scene after the pop
    }
}
