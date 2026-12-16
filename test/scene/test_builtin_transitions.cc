//
// Tests for the built-in transitions (painter.md §2.19, transitions.hh): melt, crossfade,
// fade_through, wipe and slide. Their fields and the checks made when one is given; each
// one's picture at set times, read back with screenshot(), on a render area that starts
// inside a pixel too; the step each ends at; the melt's delays, its fall and its seed.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <sdlpp/events/events.hh>

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/scene/transitions.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/screenshot.hh>

#include "scene/builtin_transitions.hh"
#include "scene/scenes_manager.hh"
#include "services/service_locator.hh"
#include "test_application.hh"

using namespace neutrino;

namespace {
    constexpr color RED{255, 0, 0, 255};
    constexpr color GREEN{0, 255, 0, 255};
    constexpr color BLUE{0, 0, 255, 255};
    constexpr color BLACK{0, 0, 0, 255};
    constexpr auto both = scene_flags::hides_below | scene_flags::pauses_below;

    using log_t = std::vector <std::string>;

    scenes_manager& empty_manager() {
        scenes_manager& mgr = service_locator::instance().get_scenes_manager();
        mgr.finish();
        REQUIRE(mgr.empty());
        return mgr;
    }

    // Delivers the queued changes as the main loop does.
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

    [[nodiscard]] color pixel_of(const image& img, int x, int y) {
        const auto px = img.get_pixel(x, y);
        REQUIRE(px.has_value());
        return color{px->r, px->g, px->b, px->a};
    }

    [[nodiscard]] bool near(const color& a, const color& b, int tolerance = 2) {
        const auto off = [tolerance](std::uint8_t u, std::uint8_t v) { return std::abs(int{u} - int{v}) > tolerance; };
        return !off(a.r, b.r) && !off(a.g, b.g) && !off(a.b, b.b) && !off(a.a, b.a);
    }

    // A pattern with a colour of its own at every render unit, never GREEN.
    void gradient() {
        const dim size = render_size();
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                draw_rect_fill(rect{x, y, 1, 1}, color{static_cast <std::uint8_t>(2 * x), static_cast <std::uint8_t>(2 * y),
                                                       128, 255});
            }
        }
    }

    // A scene that fills the render area with its colour, or draws what the test says, and
    // logs its calls as "name:call".
    class painted_scene : public base_scene {
        public:
            painted_scene(log_t& log, std::string name, color c)
                : m_log(log), m_name(std::move(name)), m_color(c) {
            }

            [[nodiscard]] scene_flags flags() const override { return both; }
            void on_enter() override { m_log.push_back(m_name + ":enter"); }
            void on_exit() override { m_log.push_back(m_name + ":exit"); }
            void on_pause() override { m_log.push_back(m_name + ":pause"); }
            void on_resume() override { m_log.push_back(m_name + ":resume"); }
            void fixed_update(sim_duration, const input_snapshot&) override {}
            void render() override {
                if (draw) {
                    draw();
                    return;
                }
                const dim size = render_size();
                draw_rect_fill(rect{0, 0, size.width, size.height}, m_color);
            }

            std::function <void()> draw;
        private:
            log_t& m_log;
            std::string m_name;
            color m_color;
    };

    // An application with an empty stack, drawn into its 100 × 100 window.
    struct fixture {
        test::test_application app{"builtin_transitions"};
        scenes_manager& mgr{empty_manager()};
        log_t log;
        /// The time the steps so far add up to, summed as a transition sums it.
        double elapsed{0.0};

        ~fixture() {
            mgr.finish();
        }

        painted_scene& first(std::string name, color c) {
            auto owned = make(std::move(name), c);
            painted_scene& s = *owned;
            mgr.push_scene_sync(std::move(owned));
            return s;
        }

        [[nodiscard]] std::unique_ptr <painted_scene> make(std::string name, color c) {
            return std::make_unique <painted_scene>(log, std::move(name), c);
        }

        // B replaces the top scene through @p t, drawing @p draw if given, GREEN otherwise;
        // the window before, as the top scene drew it.
        image change(transition t, std::function <void()> draw = {}) {
            mgr.render();
            image before = neutrino::screenshot();
            auto b = make("B", GREEN);
            b->draw = std::move(draw);
            neutrino::replace_scene(std::move(b), std::move(t));
            deliver(mgr);
            log.clear();
            elapsed = 0.0;
            return before;
        }

        void step(sim_duration dt) {
            elapsed += dt.count();
            mgr.fixed_update(dt, {});
        }

        [[nodiscard]] bool ended() const {
            return std::find(log.begin(), log.end(), "B:resume") != log.end();
        }

        [[nodiscard]] static image shot() {
            return neutrino::screenshot();
        }
    };

    // How many of the 100 × 100 window's pixels differ from what @p expected says.
    [[nodiscard]] int mismatches(const image& shot, const std::function <color(int, int)>& expected) {
        int n = 0;
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 100; ++x) {
                n += pixel_of(shot, x, y) != expected(x, y) ? 1 : 0;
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

    constexpr sim_duration quarter{0.25f};
    constexpr sim_duration one_second{1.0f};
}

TEST_SUITE("neutrino::scene built-in transitions") {
    TEST_CASE("the built-ins are structs of fields with the documented defaults, each given as a transition") {
        static_assert(std::is_aggregate_v <melt>);
        static_assert(std::is_aggregate_v <crossfade>);
        static_assert(std::is_aggregate_v <fade_through>);
        static_assert(std::is_aggregate_v <wipe>);
        static_assert(std::is_aggregate_v <slide>);
        static_assert(std::is_convertible_v <melt, transition>);
        static_assert(std::is_convertible_v <crossfade, transition>);
        static_assert(std::is_convertible_v <fade_through, transition>);
        static_assert(std::is_convertible_v <wipe, transition>);
        static_assert(std::is_convertible_v <slide, transition>);

        CHECK(melt{}.columns == 160);
        CHECK(melt{}.speed == 1.0f);
        CHECK(melt{}.seed == 0);
        CHECK(crossfade{}.duration == sim_duration{0.5f});
        CHECK(fade_through{}.duration == sim_duration{1.0f});
        CHECK(fade_through{}.color == BLACK);
        CHECK(wipe{}.duration == sim_duration{0.5f});
        CHECK(wipe{}.direction == transition_direction::left);
        CHECK(slide{}.duration == sim_duration{0.5f});
        CHECK(slide{}.direction == transition_direction::left);

        const transition t = melt{.seed = 7};
        CHECK(static_cast <bool>(t));
    }

    TEST_CASE("each built-in checks its fields when it is given: a refused one queues nothing") {
        fixture f;
        f.first("A", RED);
        const auto nan = std::numeric_limits <float>::quiet_NaN();
        const auto inf = std::numeric_limits <float>::infinity();
        const auto give = [&f](transition t) { neutrino::replace_scene(f.make("B", GREEN), std::move(t)); };

        CHECK_THROWS_WITH(give(melt{.columns = 0}), doctest::Contains("melt: columns 0 is outside 1 to 4096"));
        CHECK_THROWS_WITH(give(melt{.columns = 4097}), doctest::Contains("melt: columns 4097 is outside 1 to 4096"));
        CHECK_THROWS_WITH(give(melt{.columns = -1}), doctest::Contains("melt: columns -1 is outside 1 to 4096"));
        for (const float speed : {0.0f, -1.0f, nan, inf}) {
            CAPTURE(speed);
            CHECK_THROWS_WITH(give(melt{.speed = speed}), doctest::Contains("melt: the speed"));
        }
        for (const float d : {-0.1f, nan, inf}) {
            CAPTURE(d);
            const sim_duration bad{d};
            CHECK_THROWS_WITH(give(crossfade{.duration = bad}), doctest::Contains("crossfade: the duration"));
            CHECK_THROWS_WITH(give(fade_through{.duration = bad}), doctest::Contains("fade_through: the duration"));
            CHECK_THROWS_WITH(give(wipe{.duration = bad}), doctest::Contains("wipe: the duration"));
            CHECK_THROWS_WITH(give(slide{.duration = bad}), doctest::Contains("slide: the duration"));
        }
        CHECK_THROWS_WITH(give(fade_through{.color = color{0, 0, 0, 254}}),
                          doctest::Contains("fade_through: the colour is not opaque: its alpha is 254"));
        const auto nowhere = static_cast <transition_direction>(4);
        CHECK_THROWS_WITH(give(wipe{.direction = nowhere}),
                          doctest::Contains("wipe: the direction 4 is not left, right, up or down"));
        CHECK_THROWS_WITH(give(slide{.direction = nowhere}),
                          doctest::Contains("slide: the direction 4 is not left, right, up or down"));
        deliver(f.mgr);
        CHECK(f.log == log_t{"A:enter"});      // nothing was queued

        // The edges are given.
        const transition given[] = {melt{.columns = 1}, melt{.columns = 4096}, melt{.speed = 1e-3f},
                                    crossfade{.duration = sim_duration{0.0f}},
                                    fade_through{.duration = sim_duration{0.0f}},
                                    wipe{.duration = sim_duration{0.0f}, .direction = transition_direction::down},
                                    slide{.duration = sim_duration{0.0f}, .direction = transition_direction::up}};
        for (const transition& t : given) {
            CHECK(static_cast <bool>(t));
        }
    }

    TEST_CASE("crossfade: the old picture fades out over the new scene, linearly in the fixed steps") {
        fixture f;
        f.first("A", RED);
        (void) f.change(crossfade{.duration = one_second});
        CHECK(pixel_of(fixture::shot(), 50, 50) == RED);   // before the first step: the start
        f.step(quarter);
        CHECK(near(pixel_of(fixture::shot(), 50, 50), color{191, 64, 0, 255}));
        f.step(quarter);
        CHECK(near(pixel_of(fixture::shot(), 50, 50), color{128, 127, 0, 255}));
        f.step(quarter);
        CHECK(near(pixel_of(fixture::shot(), 50, 50), color{64, 191, 0, 255}));
        CHECK_FALSE(f.ended());
        f.step(quarter);
        CHECK(f.ended());
        CHECK(pixel_of(fixture::shot(), 50, 50) == GREEN);
    }

    TEST_CASE("fade_through: the old picture to the colour in the first half, the colour to the new scene in the second") {
        fixture f;
        f.first("A", RED);
        color through = BLACK;
        SUBCASE("black, by default") {
            (void) f.change(fade_through{});
        }
        SUBCASE("a colour") {
            through = BLUE;
            (void) f.change(fade_through{.color = BLUE});
        }
        const auto mix = [](color a, color b, double t) {
            const auto m = [t](std::uint8_t u, std::uint8_t v) {
                return static_cast <std::uint8_t>(std::lround(u + (v - u) * t));
            };
            return color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), 255};
        };
        CHECK(pixel_of(fixture::shot(), 50, 50) == RED);
        f.step(quarter);
        CHECK(near(pixel_of(fixture::shot(), 50, 50), mix(RED, through, 0.5)));
        f.step(quarter);
        CHECK(pixel_of(fixture::shot(), 50, 50) == through);
        f.step(quarter);
        CHECK(near(pixel_of(fixture::shot(), 50, 50), mix(GREEN, through, 0.5)));
        CHECK_FALSE(f.ended());
        f.step(quarter);
        CHECK(f.ended());
        CHECK(pixel_of(fixture::shot(), 50, 50) == GREEN);
    }

    TEST_CASE("fade_through's colour covers the pixels the old picture covers, under any presentation") {
        // The render area can start inside a pixel: the old picture holds the pixels whose
        // centres are in it, and the colour covers those, the same on every renderer. Both
        // scenes draw nothing, so the window is black where the colour is not.
        fixture f;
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
        const auto area = get_renderer().get_logical_presentation_rect();
        REQUIRE(area.has_value());
        const auto in_area = [&area](int x, int y) {
            const double cx = x + 0.5;
            const double cy = y + 0.5;
            return cx >= area->x && cx < static_cast <double>(area->x) + area->w
                   && cy >= area->y && cy < static_cast <double>(area->y) + area->h;
        };
        painted_scene& a = f.first("A", RED);
        a.draw = [] {};
        (void) f.change(fade_through{.duration = one_second, .color = BLUE}, [] {});
        const auto half = [&in_area](int x, int y) { return in_area(x, y) ? color{0, 0, 128, 255} : BLACK; };
        f.step(quarter);                       // half the colour over the old picture
        CHECK(mismatches(fixture::shot(), half) == 0);
        f.step(quarter);                       // the colour whole, at the middle
        CHECK(mismatches(fixture::shot(), [&in_area](int x, int y) { return in_area(x, y) ? BLUE : BLACK; }) == 0);
        f.step(quarter);                       // half the colour over the new scene
        CHECK(mismatches(fixture::shot(), half) == 0);
    }

    TEST_CASE("wipe: an edge moving in the direction uncovers the new scene; the old picture stays still") {
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        transition_direction d = transition_direction::left;
        std::function <bool(int, int)> old_at;      // where the old picture is left at a quarter
        SUBCASE("left") { d = transition_direction::left; old_at = [](int x, int) { return x < 75; }; }
        SUBCASE("right") { d = transition_direction::right; old_at = [](int x, int) { return x >= 25; }; }
        SUBCASE("up") { d = transition_direction::up; old_at = [](int, int y) { return y < 75; }; }
        SUBCASE("down") { d = transition_direction::down; old_at = [](int, int y) { return y >= 25; }; }
        const image before = f.change(wipe{.duration = one_second, .direction = d});
        CHECK(mismatches(fixture::shot(), [&before](int x, int y) { return pixel_of(before, x, y); }) == 0);
        f.step(quarter);
        CHECK(mismatches(fixture::shot(), [&](int x, int y) {
            return old_at(x, y) ? pixel_of(before, x, y) : GREEN;
        }) == 0);
        f.step(quarter);
        f.step(quarter);
        CHECK_FALSE(f.ended());
        f.step(quarter);
        CHECK(f.ended());
        CHECK(mismatches(fixture::shot(), [](int, int) { return GREEN; }) == 0);
    }

    TEST_CASE("slide: the old picture slides out in the direction, uncovering the new scene") {
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        transition_direction d = transition_direction::left;
        int dx = 0;                                 // where a pixel of the old picture is a quarter in
        int dy = 0;
        SUBCASE("left") { d = transition_direction::left; dx = -25; }
        SUBCASE("right") { d = transition_direction::right; dx = 25; }
        SUBCASE("up") { d = transition_direction::up; dy = -25; }
        SUBCASE("down") { d = transition_direction::down; dy = 25; }
        const image before = f.change(slide{.duration = one_second, .direction = d});
        f.step(quarter);
        CHECK(mismatches(fixture::shot(), [&](int x, int y) {
            const int ox = x - dx;
            const int oy = y - dy;
            return ox >= 0 && ox < 100 && oy >= 0 && oy < 100 ? pixel_of(before, ox, oy) : GREEN;
        }) == 0);
        f.step(quarter);
        f.step(quarter);
        CHECK_FALSE(f.ended());
        f.step(quarter);
        CHECK(f.ended());
        CHECK(mismatches(fixture::shot(), [](int, int) { return GREEN; }) == 0);
    }

    TEST_CASE("wipe and slide on a render area that starts inside a pixel: the old picture keeps its pixels") {
        // 51 × 100 units letterboxed on 100 × 100: the render area at x 24.5, a pixel a unit.
        // The old picture holds the pixels 24 .. 74.
        fixture f;
        const presentation_off restore;
        REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        SUBCASE("wipe left, a quarter: the pixels whose centres are left of the edge stay") {
            // The edge at 51 × 0.75 = 38.25 units, pixel 62.75: the pixels 24 .. 62 stay.
            const image before = f.change(wipe{.duration = one_second});
            f.step(quarter);
            const image shot = fixture::shot();
            for (int y : {0, 50, 99}) {
                CAPTURE(y);
                for (int x = 24; x <= 62; ++x) {
                    CAPTURE(x);
                    CHECK(pixel_of(shot, x, y) == pixel_of(before, x, y));
                }
                CHECK(pixel_of(shot, 63, y) == GREEN);
                CHECK(pixel_of(shot, 73, y) == GREEN);
            }
        }
        SUBCASE("slide left, a quarter: moved by whole pixels, as they are") {
            // 12.75 units out: the part from pixel 37.25 holds the pixels 37 .. 74; moved by
            // 13 pixels it lands on 24 .. 61.
            const image before = f.change(slide{.duration = one_second});
            f.step(quarter);
            const image shot = fixture::shot();
            for (int y : {0, 50, 99}) {
                CAPTURE(y);
                for (int x = 24; x <= 61; ++x) {
                    CAPTURE(x);
                    CHECK(pixel_of(shot, x, y) == pixel_of(before, x + 13, y));
                }
                CHECK(pixel_of(shot, 62, y) == GREEN);
                CHECK(pixel_of(shot, 73, y) == GREEN);
            }
        }
    }

    TEST_CASE("a duration of 0 ends at the first update; a frame drawn before it shows the new scene alone") {
        fixture f;
        f.first("A", RED);
        constexpr sim_duration none{0.0f};
        SUBCASE("crossfade") { (void) f.change(crossfade{.duration = none}); }
        SUBCASE("fade_through") { (void) f.change(fade_through{.duration = none}); }
        SUBCASE("wipe left") { (void) f.change(wipe{.duration = none}); }
        SUBCASE("wipe right") { (void) f.change(wipe{.duration = none, .direction = transition_direction::right}); }
        SUBCASE("wipe down") { (void) f.change(wipe{.duration = none, .direction = transition_direction::down}); }
        SUBCASE("slide right") { (void) f.change(slide{.duration = none, .direction = transition_direction::right}); }
        SUBCASE("slide up") { (void) f.change(slide{.duration = none, .direction = transition_direction::up}); }
        CHECK(mismatches(fixture::shot(), [](int, int) { return GREEN; }) == 0);
        CHECK_FALSE(f.ended());
        f.step(sim_duration{1.0f / 60.0f});
        CHECK(f.ended());
    }

    TEST_CASE("a timed one ends at the first step that reaches its duration") {
        // The application's default step, 1/120 s, as a float: 60 of them summed in float come
        // to 0.49999985 s, short of 0.5 s; the time is summed in double.
        fixture f;
        f.first("A", RED);
        constexpr sim_duration step{1.0f / 120.0f};
        int steps = 0;
        SUBCASE("crossfade") { (void) f.change(crossfade{}); steps = 60; }
        SUBCASE("fade_through") { (void) f.change(fade_through{}); steps = 120; }
        SUBCASE("wipe") { (void) f.change(wipe{}); steps = 60; }
        SUBCASE("slide") { (void) f.change(slide{}); steps = 60; }
        for (int i = 1; i < steps; ++i) {
            f.step(step);
        }
        CHECK_FALSE(f.ended());
        f.step(step);
        CHECK(f.ended());                      // the step that reaches the duration
    }

    TEST_CASE("melt's delays: the first 0 to 15 ticks, each next one within one step of its neighbour's, within 0 to 15") {
        std::set <int> firsts;
        std::set <int> steps;
        std::set <int> seen;
        for (std::uint64_t seed = 0; seed < 64; ++seed) {
            CAPTURE(seed);
            const std::vector <int> d = detail::melt_delays(seed, 4096);
            REQUIRE(d.size() == 4096);
            firsts.insert(d[0]);
            for (std::size_t i = 0; i < d.size(); ++i) {
                REQUIRE(d[i] >= 0);
                REQUIRE(d[i] <= 15);
                seen.insert(d[i]);
                if (i > 0) {
                    REQUIRE(std::abs(d[i] - d[i - 1]) <= 1);
                    steps.insert(d[i] - d[i - 1]);
                }
            }
            CHECK(detail::melt_delays(seed, 4096) == d);   // the same seed, the same delays
        }
        CHECK(firsts.size() >= 8);             // the first is random
        CHECK(steps == std::set <int>{-1, 0, 1});
        CHECK(seen.size() == 16);
        CHECK(detail::melt_delays(1, 4096) != detail::melt_delays(2, 4096));
        CHECK(detail::melt_delays(5, 1).size() == 1);
        // The same on every platform and build: euler's PCG32, no standard distribution.
        CHECK(detail::melt_delays(7, 12) == std::vector <int>{6, 7, 6, 5, 4, 3, 3, 4, 4, 3, 2, 1});
    }

    TEST_CASE("melt's fall: Doom's at whole ticks, linear between") {
        CHECK(detail::melt_fallen(-3.0) == 0.0);
        CHECK(detail::melt_fallen(0.0) == 0.0);
        CHECK(detail::melt_fallen(1.0) == 1.0);
        CHECK(detail::melt_fallen(2.0) == 3.0);
        CHECK(detail::melt_fallen(3.0) == 7.0);
        CHECK(detail::melt_fallen(4.0) == 15.0);
        CHECK(detail::melt_fallen(5.0) == 31.0);
        CHECK(detail::melt_fallen(6.0) == 39.0);
        CHECK(detail::melt_fallen(26.125) == 200.0);
        CHECK(detail::melt_fallen(0.5) == 0.5);
        CHECK(detail::melt_fallen(2.5) == 5.0);
        CHECK(detail::melt_fallen(4.5) == 23.0);
        CHECK(detail::melt_fallen(5.5) == 35.0);
    }

    TEST_CASE("melt: the picture at set times, each column's top fallen by its delay and Doom's fall, the new scene above") {
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        constexpr std::uint64_t seed = 11;
        constexpr int columns = 50;            // 2 pixels each
        float speed = 1.0f;
        SUBCASE("speed 1") { speed = 1.0f; }
        SUBCASE("speed 2") { speed = 2.0f; }
        CAPTURE(speed);
        const std::vector <int> delays = detail::melt_delays(seed, columns);
        const image before = f.change(melt{.columns = columns, .speed = speed, .seed = seed});
        // The rule the docs give, on the float parts the melt draws: a column's part still in
        // the area, the pixels whose centres are in it, moved down by whole pixels.
        const auto expected = [&](int x, int y) {
            const double ticks = f.elapsed * (35.0 * speed);
            const double fallen = 100.0 * detail::melt_fallen(ticks - delays[static_cast <std::size_t>(x / 2)]) / 200.0;
            if (fallen >= 100.0) {
                return GREEN;
            }
            const auto moved = static_cast <int>(std::ceil(static_cast <double>(static_cast <float>(fallen)) - 0.5));
            const auto kept = static_cast <int>(std::ceil(static_cast <double>(static_cast <float>(100.0 - fallen)) - 0.5));
            return y >= moved && y < moved + kept ? pixel_of(before, x, y - moved) : GREEN;
        };
        CHECK(mismatches(fixture::shot(), expected) == 0);
        int moving = 0;
        for (int i = 0; i < 6; ++i) {
            f.step(sim_duration{0.1f});
            CAPTURE(f.elapsed);
            const image shot = fixture::shot();
            CHECK(mismatches(shot, expected) == 0);
            moving += pixel_of(shot, 0, 0) == GREEN ? 1 : 0;
        }
        CHECK(moving > 0);
    }

    TEST_CASE("melt: the same seed falls the same way; another seed another way") {
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        const auto fall = [&f](std::uint64_t seed) {
            f.mgr.render();
            neutrino::push_scene(f.make("B", GREEN), melt{.seed = seed});
            deliver(f.mgr);
            for (int i = 0; i < 12; ++i) {
                f.step(sim_duration{1.0f / 60.0f});
            }
            image shot = fixture::shot();
            neutrino::pop_scene();             // A again, as it was
            deliver(f.mgr);
            return shot;
        };
        const image first = fall(3);
        const image again = fall(3);
        const image other = fall(4);
        int same = 0;
        int differ = 0;
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 100; ++x) {
                same += pixel_of(first, x, y) == pixel_of(again, x, y) ? 1 : 0;
                differ += pixel_of(first, x, y) != pixel_of(other, x, y) ? 1 : 0;
            }
        }
        CHECK(same == 100 * 100);
        CHECK(differ > 0);
    }

    TEST_CASE("melt: it ends at the first step after which every column has fallen out") {
        fixture f;
        f.first("A", RED);
        constexpr std::uint64_t seed = 5;
        float speed = 1.0f;
        SUBCASE("speed 1") { speed = 1.0f; }
        SUBCASE("speed 2") { speed = 2.0f; }
        SUBCASE("speed 0.5") { speed = 0.5f; }
        CAPTURE(speed);
        const std::vector <int> delays = detail::melt_delays(seed, 160);
        const int longest = *std::max_element(delays.begin(), delays.end());
        (void) f.change(melt{.speed = speed, .seed = seed});
        constexpr sim_duration step{1.0f / 60.0f};
        int steps = 0;
        while (!f.ended()) {
            REQUIRE(steps < 1000);
            const bool out = detail::melt_fallen((f.elapsed + step.count()) * (35.0 * speed) - longest) >= 200.0;
            f.step(step);
            ++steps;
            CHECK(f.ended() == out);
        }
        // 15 ticks at most of delay and 26.125 of fall: at most 1.175 s at speed 1.
        CHECK(f.elapsed <= (15.0 + 26.125) / 35.0 / speed + step.count());
        CHECK(mismatches(fixture::shot(), [](int, int) { return GREEN; }) == 0);
    }

    TEST_CASE("melt: neighbouring columns meet, with no pixel between them or shared, however many there are") {
        // Before any step no column has fallen: the old picture whole, as it was. Columns of
        // 2.5 pixels have their edges on pixel centres.
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        int columns = 0;
        SUBCASE("3") { columns = 3; }
        SUBCASE("40: edges on pixel centres") { columns = 40; }
        SUBCASE("160") { columns = 160; }
        SUBCASE("4096: more than the pixels") { columns = 4096; }
        CAPTURE(columns);
        const image before = f.change(melt{.columns = columns});
        CHECK(mismatches(fixture::shot(), [&before](int x, int y) { return pixel_of(before, x, y); }) == 0);
    }

    TEST_CASE("a game's own transition can hold a built-in and draw through it") {
        struct framed {
            transition inner = crossfade{.duration = sim_duration{1.0f}};

            void update(sim_duration dt) { inner.update(dt); }
            void draw(const transition_frame& f) const {
                inner.draw(f);
                draw_rect_fill(rect{0, 0, 100, 10}, BLUE);
            }
            [[nodiscard]] bool finished() const { return inner.finished(); }
        };
        fixture f;
        f.first("A", RED);
        (void) f.change(framed{});
        f.step(sim_duration{0.5f});
        const image shot = fixture::shot();
        CHECK(pixel_of(shot, 50, 5) == BLUE);
        CHECK(near(pixel_of(shot, 50, 50), color{128, 127, 0, 255}));
        f.step(sim_duration{0.5f});
        CHECK(f.ended());
    }

    TEST_CASE("drawn through a game's own transition, a built-in keeps to the painter state's clip") {
        // fade_through's colour is filled in whole pixels: the clip, given in render units,
        // keeps to the same pixels.
        struct clipped {
            transition inner = fade_through{.duration = sim_duration{1.0f}, .color = BLUE};

            void update(sim_duration dt) { inner.update(dt); }
            void draw(const transition_frame& f) const {
                const auto state = scoped_state(painter_state{.clip = rect{0, 0, 50, 100}});
                inner.draw(f);
            }
            [[nodiscard]] bool finished() const { return inner.finished(); }
        };
        fixture f;
        f.first("A", RED);
        (void) f.change(clipped{});
        SUBCASE("the colour whole, at the middle") {
            f.step(sim_duration{0.5f});
            CHECK(mismatches(fixture::shot(), [](int x, int) { return x < 50 ? BLUE : GREEN; }) == 0);
        }
        SUBCASE("half the colour over the old picture") {
            f.step(sim_duration{0.25f});
            const image shot = fixture::shot();
            CHECK(near(pixel_of(shot, 49, 50), color{127, 0, 128, 255}));
            CHECK(pixel_of(shot, 50, 50) == GREEN);
        }
    }
}
