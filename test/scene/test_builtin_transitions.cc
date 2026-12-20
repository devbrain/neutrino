//
// Tests for the built-in transitions (painter.md §2.19, builtin_transitions.hh): melt, crossfade,
// fade_through, wipe and slide. Their fields and the checks made when one is given; each
// one's picture at set times, read back with screenshot(), on a render area that starts
// inside a pixel too; the step each ends at; the melt's delays, its fall and its seed.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <sdlpp/events/events.hh>
#include <sdlpp/video/pixels.hh>

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/builtin_transitions.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/texture/screenshot.hh>

#include "scene/transition_math.hh"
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

    // A pixel of @p img, read without an assertion of its own: {1, 2, 3, 4}, which no check
    // expects, if it cannot be read.
    [[nodiscard]] color at(const image& img, int x, int y) {
        const auto px = img.get_pixel(x, y);
        return px ? color{px->r, px->g, px->b, px->a} : color{1, 2, 3, 4};
    }

    // The 100 × 100 window's pixels of an image, each read once, as at() reads it: for checks
    // over every pixel.
    class window_pixels {
        public:
            explicit window_pixels(const image& img)
                : m_colors(100 * 100) {
                const std::span <const std::uint8_t> bytes = img.pixels();
                const sdlpp::pixel_format_enum format = img.format();
                if (bytes.empty() || sdlpp::bytes_per_pixel(format) != 4 || img.width() < 100 || img.height() < 100) {
                    for (int y = 0; y < 100; ++y) {
                        for (int x = 0; x < 100; ++x) {
                            m_colors[index(x, y)] = at(img, x, y);
                        }
                    }
                    return;
                }
                // What get_pixel does for a pixel of 4 bytes, which no palette maps: the format's details
                // looked up once.
                const sdlpp::pixel_format details(format);
                const std::size_t pitch = img.pitch();
                for (int y = 0; y < 100; ++y) {
                    for (int x = 0; x < 100; ++x) {
                        std::uint32_t value = 0;
                        std::memcpy(&value, bytes.data() + static_cast <std::size_t>(y) * pitch
                                            + static_cast <std::size_t>(x) * 4, sizeof(value));
                        m_colors[index(x, y)] = details.get_rgba(value);
                    }
                }
            }

            [[nodiscard]] color operator()(int x, int y) const { return m_colors[index(x, y)]; }

        private:
            [[nodiscard]] static std::size_t index(int x, int y) {
                return static_cast <std::size_t>(y) * 100 + static_cast <std::size_t>(x);
            }

            std::vector <color> m_colors;
    };

    // How many of the 100 × 100 window's pixels @p fits(x, y, colour) refuses.
    template<class Fits>
    [[nodiscard]] int wrong(const window_pixels& shot, const Fits& fits) {
        int n = 0;
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 100; ++x) {
                n += fits(x, y, shot(x, y)) ? 0 : 1;
            }
        }
        return n;
    }

    // How far from a tie a value is taken to be on its side: the docs' rules are checked,
    // not the floats the engine computes them in.
    constexpr double tie = 1e-3;

    // Where the presentation puts the render area in the window: its pixels, and its units.
    struct presented {
        double x, y, w, h;
        double units_w, units_h;

        [[nodiscard]] static presented now() {
            const auto r = get_renderer().get_logical_presentation_rect();
            REQUIRE(r.has_value());
            const dim units = render_size();
            const auto uw = static_cast <double>(units.width);
            const auto uh = static_cast <double>(units.height);
            if (!(r->w > 0.0f && r->h > 0.0f)) {
                return {0.0, 0.0, uw, uh, uw, uh};     // no presentation: the window, 1:1
            }
            return {r->x, r->y, r->w, r->h, uw, uh};
        }

        // A position in render units, in window pixels.
        [[nodiscard]] double px(double u) const { return x + u * w / units_w; }
        [[nodiscard]] double py(double u) const { return y + u * h / units_h; }
        // The pixels per render unit.
        [[nodiscard]] double scale_x() const { return w / units_w; }
        [[nodiscard]] double scale_y() const { return h / units_h; }

        // Whether the pixel's centre is in the render area: the old picture's pixels.
        [[nodiscard]] bool inside(int px_x, int px_y) const {
            const double cx = px_x + 0.5;
            const double cy = px_y + 0.5;
            return cx >= x && cx < x + w && cy >= y && cy < y + h;
        }
    };

    // One or two whole-pixel moves, iterated in order.
    struct whole_moves {
        std::array <int, 2> moves;
        std::size_t count;

        [[nodiscard]] const int* begin() const { return moves.data(); }
        [[nodiscard]] const int* end() const { return moves.data() + count; }
    };

    // The whole-pixel moves the centre rule gives for a move of @p d pixels: one, or both
    // at a tie.
    [[nodiscard]] whole_moves moves_of(double d) {
        const auto lo = static_cast <int>(std::ceil(d - tie - 0.5));
        const auto hi = static_cast <int>(std::ceil(d + tie - 0.5));
        return lo == hi ? whole_moves{{lo, lo}, 1} : whole_moves{{lo, hi}, 2};
    }

    // Whether a pixel centre at @p c is in [@p from, @p to): 1 in, 0 out, -1 at a tie.
    [[nodiscard]] int in_span(double c, double from, double to) {
        if (std::abs(c - from) < tie || std::abs(c - to) < tie) {
            return -1;
        }
        return c >= from && c < to ? 1 : 0;
    }

    // What a pixel of the old picture moved by whole pixels shows at (@p x, @p y): the old
    // pixel the move brings there if it is one the window showed, the new scene GREEN
    // otherwise, also where the render area reaches past the window and the picture holds
    // nothing; the bars outside the render area as they were.
    [[nodiscard]] bool moved_fits(const window_pixels& before, const presented& p, int x, int y, color got,
                                  double dx, double dy) {
        if (!p.inside(x, y)) {
            return got == before(x, y);
        }
        const whole_moves vertical = moves_of(dy);
        for (const int mx : moves_of(dx)) {
            for (const int my : vertical) {
                const int sx = x - mx;
                const int sy = y - my;
                const bool on_window = sx >= 0 && sx < 100 && sy >= 0 && sy < 100;
                const color want = p.inside(sx, sy) && on_window ? before(sx, sy) : GREEN;
                if (got == want) {
                    return true;
                }
            }
        }
        return false;
    }

    // None, the ten presentations step 2's old picture is checked under (render areas on
    // whole pixels and inside pixels, bars and overscan), and two at 1.25 pixels a unit. SDL
    // floors a presented size and centres it, so a render area's edges lie on whole or half
    // pixels.
    struct presentation {
        const char* name;
        int w;
        int h;
        sdlpp::logical_presentation mode;
    };

    constexpr presentation presentations[] = {
        {"none", 0, 0, sdlpp::logical_presentation::disabled},
        {"letterbox, a whole pixel in", 50, 25, sdlpp::logical_presentation::letterbox},
        {"letterbox, y 24.5", 100, 51, sdlpp::logical_presentation::letterbox},
        {"letterbox, x 24.5", 51, 100, sdlpp::logical_presentation::letterbox},
        {"integer scale, 0.5, 0.5", 33, 33, sdlpp::logical_presentation::integer_scale},
        {"integer scale larger than the window, x -0.5", 101, 100, sdlpp::logical_presentation::integer_scale},
        {"overscan, x -50", 200, 100, sdlpp::logical_presentation::overscan},
        {"overscan, x -0.5", 101, 100, sdlpp::logical_presentation::overscan},
        {"overscan, y -0.5", 100, 101, sdlpp::logical_presentation::overscan},
        {"overscan, x -1.5", 103, 100, sdlpp::logical_presentation::overscan},
        {"stretch", 30, 40, sdlpp::logical_presentation::stretch},
        {"letterbox, 1.25 a unit: y 23.5", 80, 43, sdlpp::logical_presentation::letterbox},
        {"letterbox, 1.25 a unit: x 23.5", 43, 80, sdlpp::logical_presentation::letterbox},
    };

    // How many of the 100 × 100 window's pixels @p shot does not show as a melt of columns
    // with @p delays shows them @p ticks after the change, over the window @p before, under
    // the presentation @p p. A column is the pixels whose centres are between its edges; it
    // moves down by its fall, rounded to whole pixels by the centre rule; what leaves the
    // render area is not drawn, and nothing changes outside it.
    [[nodiscard]] int melt_wrong(const window_pixels& shot, const window_pixels& before, const presented& p,
                                 const std::vector <int>& delays, double ticks) {
        const auto columns = static_cast <int>(delays.size());
        std::vector <double> edges;            // the columns' edges, in window pixels
        for (int i = 0; i <= columns; ++i) {
            edges.push_back(p.px(p.units_w * i / columns));
        }
        return wrong(shot, [&](int x, int y, color got) {
            if (!p.inside(x, y)) {
                return got == before(x, y);
            }
            const double c = x + 0.5;
            const auto i = static_cast <int>(std::upper_bound(edges.begin(), edges.end(), c) - edges.begin()) - 1;
            for (int k = std::max(0, i - 1); k <= std::min(columns - 1, i + 1); ++k) {
                const auto at_k = static_cast <std::size_t>(k);
                if (in_span(c, edges[at_k], edges[at_k + 1]) == 0) {
                    continue;                  // not this column's pixel
                }
                const double fallen = p.units_h * detail::melt_fallen(ticks - delays[at_k]) / 200.0;
                const double down = fallen >= p.units_h ? 1e9 : fallen * p.scale_y();
                if (moved_fits(before, p, x, y, got, 0.0, down)) {
                    return true;
                }
            }
            return false;
        });
    }

    constexpr transition_direction directions[] = {transition_direction::left, transition_direction::right,
                                                   transition_direction::up, transition_direction::down};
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
        // Each throws while the argument is made, before the stack call is entered: nothing
        // reaches the stack.
        deliver(f.mgr);
        CHECK(f.log == log_t{"A:enter"});

        // The edges are given.
        CHECK_NOTHROW((void) transition(melt{.columns = 1}));
        CHECK_NOTHROW((void) transition(melt{.columns = 4096}));
        CHECK_NOTHROW((void) transition(melt{.speed = 1e-3f}));
        CHECK_NOTHROW((void) transition(crossfade{.duration = sim_duration{0.0f}}));
        CHECK_NOTHROW((void) transition(fade_through{.duration = sim_duration{0.0f}}));
        CHECK_NOTHROW((void) transition(wipe{.duration = sim_duration{0.0f}, .direction = transition_direction::down}));
        CHECK_NOTHROW((void) transition(slide{.duration = sim_duration{0.0f}, .direction = transition_direction::up}));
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

    TEST_CASE("wipe and slide, every direction, under every presentation: the pixels the rules give, within the render area") {
        // Every step of a quarter-second wipe or slide at 1/120 s. A wipe keeps the old pixels
        // whose centres the edge has not passed; a slide moves the whole old picture by whole
        // pixels, the move rounded by the centre rule. Outside the render area nothing changes,
        // and no draw is refused: a part's edge an ulp past an area edge on a pixel centre
        // takes no pixel outside.
        for (const presentation& pr : presentations) {
            for (const transition_direction d : directions) {
                for (const bool sliding : {false, true}) {
                    CAPTURE(pr.name);
                    CAPTURE(static_cast <int>(d));
                    CAPTURE(sliding);
                    fixture f;
                    const presentation_off restore;
                    REQUIRE(get_renderer().set_logical_presentation(pr.w, pr.h, pr.mode));
                    painted_scene& a = f.first("A", RED);
                    a.draw = gradient;
                    const sim_duration duration{0.25f};
                    const window_pixels before(sliding ? f.change(slide{.duration = duration, .direction = d})
                                                       : f.change(wipe{.duration = duration, .direction = d}));
                    const presented p = presented::now();
                    int refused = 0;
                    for (int i = 1; i < 30; ++i) {
                        f.step(sim_duration{1.0f / 120.0f});
                        const double progress = f.elapsed / duration.count();
                        const double ux = p.units_w * progress;
                        const double uy = p.units_h * progress;
                        // The slide's move, in render units, then in window pixels.
                        const double dx = d == transition_direction::left ? -ux
                                          : d == transition_direction::right ? ux : 0.0;
                        const double dy = d == transition_direction::up ? -uy
                                          : d == transition_direction::down ? uy : 0.0;
                        const double move_x = dx * p.scale_x();
                        const double move_y = dy * p.scale_y();
                        // The part the wipe's edge has not passed, in window pixels.
                        double x0 = p.px(0.0);
                        double x1 = p.px(p.units_w);
                        double y0 = p.py(0.0);
                        double y1 = p.py(p.units_h);
                        switch (d) {
                            case transition_direction::left: x1 = p.px(p.units_w - ux); break;
                            case transition_direction::right: x0 = p.px(ux); break;
                            case transition_direction::up: y1 = p.py(p.units_h - uy); break;
                            case transition_direction::down: y0 = p.py(uy); break;
                        }
                        const window_pixels shot(fixture::shot());
                        refused += wrong(shot, [&](int x, int y, color got) {
                            if (sliding) {
                                return moved_fits(before, p, x, y, got, move_x, move_y);
                            }
                            if (!p.inside(x, y)) {
                                return got == before(x, y);
                            }
                            const int ix = in_span(x + 0.5, x0, x1);
                            const int iy = in_span(y + 0.5, y0, y1);
                            const bool old = got == before(x, y);
                            if (ix == -1 || iy == -1) {
                                return old || got == GREEN;
                            }
                            return ix == 1 && iy == 1 ? old : got == GREEN;
                        });
                    }
                    CHECK(refused == 0);
                    CHECK_FALSE(f.ended());
                    f.step(sim_duration{1.0f / 120.0f});
                    CHECK(f.ended());                  // 30 steps: 0.25 s
                }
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

    TEST_CASE("a timed one ends at the step nearest its duration, whatever the step's float error") {
        // 1/100 s and 1/50 s are a little short as floats: 50 of the one come to 0.49999999 s.
        // A timed built-in ends at the first update after which less than half a step remains.
        struct period {
            float step;
            int crossfade;                     // steps for 0.5 s
            int fade_through;                  // steps for 1 s
        };
        for (const period pe : {period{1.0f / 120.0f, 60, 120}, period{1.0f / 100.0f, 50, 100},
                                period{1.0f / 60.0f, 30, 60}, period{1.0f / 50.0f, 25, 50},
                                period{1.0f / 30.0f, 15, 30}}) {
            for (int which = 0; which < 4; ++which) {
                CAPTURE(pe.step);
                CAPTURE(which);
                fixture f;
                f.first("A", RED);
                int steps = pe.crossfade;
                switch (which) {
                    case 0: (void) f.change(crossfade{}); break;
                    case 1: (void) f.change(fade_through{}); steps = pe.fade_through; break;
                    case 2: (void) f.change(wipe{}); break;
                    default: (void) f.change(slide{}); break;
                }
                for (int i = 1; i < steps; ++i) {
                    f.step(sim_duration{pe.step});
                }
                CHECK_FALSE(f.ended());
                f.step(sim_duration{pe.step});
                CHECK(f.ended());
            }
        }
        // Between two steps, the nearer: 0.504 s is 50 steps of 1/100 s, 0.506 s is 51.
        CHECK(detail::transition_ended(50 * 0.01, 0.01, 0.504));
        CHECK_FALSE(detail::transition_ended(49 * 0.01, 0.01, 0.504));
        CHECK_FALSE(detail::transition_ended(50 * 0.01, 0.01, 0.506));
        CHECK(detail::transition_ended(51 * 0.01, 0.01, 0.506));
        CHECK(detail::transition_ended(1.0 / 120.0, 1.0 / 120.0, 0.0));  // a duration of 0: at the first
        CHECK_FALSE(detail::transition_ended(0.0, 0.0, 0.0));            // not before it
    }

    TEST_CASE("a long one ends at the step nearest its duration too: the time is summed in double") {
        // Summed in float, 7200 steps of 1/120 s fall short of 60 s by more than half a step,
        // and 14400 pass 120 s by more: the one would end a step early, the other a step late.
        for (const int steps : {7200, 14400}) {
            CAPTURE(steps);
            fixture f;
            f.first("A", RED);
            (void) f.change(crossfade{.duration = sim_duration{static_cast <float>(steps) / 120.0f}});
            for (int i = 1; i < steps; ++i) {
                f.step(sim_duration{1.0f / 120.0f});
            }
            CHECK_FALSE(f.ended());
            f.step(sim_duration{1.0f / 120.0f});
            CHECK(f.ended());
        }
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

    TEST_CASE("melt, under every presentation: each whole column moved down by whole pixels, by its delay and Doom's fall") {
        // Every step at 1/120 s of a melt at speed 4, whose columns' edges the window's pixel
        // centres are on (51 columns of a unit) or are not (160).
        for (const presentation& pr : presentations) {
            for (const int columns : {51, 160}) {
                CAPTURE(pr.name);
                CAPTURE(columns);
                fixture f;
                const presentation_off restore;
                REQUIRE(get_renderer().set_logical_presentation(pr.w, pr.h, pr.mode));
                painted_scene& a = f.first("A", RED);
                a.draw = gradient;
                constexpr std::uint64_t seed = 11;
                constexpr float speed = 4.0f;
                const std::vector <int> delays = detail::melt_delays(seed, columns);
                const window_pixels before(f.change(melt{.columns = columns, .speed = speed, .seed = seed}));
                const presented p = presented::now();
                int refused = 0;
                int steps = 0;
                while (!f.ended()) {
                    REQUIRE(steps < 200);
                    f.step(sim_duration{1.0f / 120.0f});
                    ++steps;
                    refused += melt_wrong(window_pixels(fixture::shot()), before, p, delays, f.elapsed * 35.0 * speed);
                }
                CHECK(refused == 0);
                CHECK(steps > 1);
            }
        }
    }

    TEST_CASE("melt: a column fallen an exact half pixel keeps its bottom row the old picture's") {
        // With no presentation a row is half a pixel; after exactly 0.5 s at speed 1, 17.5
        // ticks, every column has fallen an odd number of rows, and none out. Moved as a
        // whole, a column covers the area to its bottom; its top part alone, the area's height
        // less the fall, would end on a pixel's centre and leave the bottom row to the new
        // scene.
        fixture f;
        painted_scene& a = f.first("A", RED);
        a.draw = gradient;
        const std::vector <int> delays = detail::melt_delays(0, 160);
        const window_pixels before(f.change(melt{}));
        f.step(sim_duration{0.25f});
        f.step(sim_duration{0.25f});
        REQUIRE(f.elapsed == 0.5);
        for (const int d : delays) {
            const double rows = detail::melt_fallen(17.5 - d);
            REQUIRE(rows < 200.0);
            REQUIRE(std::fmod(rows, 2.0) == 1.0);
        }
        CHECK(melt_wrong(window_pixels(fixture::shot()), before, presented::now(), delays, 17.5) == 0);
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

    TEST_CASE("the render size changing while one runs: nothing refused, and the melt's columns still meet") {
        // The old picture is taken on a render area at x 24.5, 51 pixels wide; then the render
        // size changes and the picture is stretched over the new area. A melt of 160 columns
        // has columns narrower than a pixel of the old picture: each still draws, so the
        // bottom row, which nothing has fallen from yet, is the old picture's all along. The
        // wipe draws a part of the area and the slide the whole area moved; before its first
        // step the slide draws the whole area where it is, as crossfade and fade_through do.
        struct change {
            int w;
            int h;
            sdlpp::logical_presentation mode;
        };
        for (const change ch : {change{20, 100, sdlpp::logical_presentation::letterbox},
                                change{26, 100, sdlpp::logical_presentation::letterbox},
                                change{33, 33, sdlpp::logical_presentation::stretch},
                                change{77, 91, sdlpp::logical_presentation::stretch},
                                change{101, 100, sdlpp::logical_presentation::letterbox},
                                change{150, 100, sdlpp::logical_presentation::letterbox},
                                change{200, 100, sdlpp::logical_presentation::overscan},
                                change{0, 0, sdlpp::logical_presentation::disabled}}) {
            for (int which = 0; which < 3; ++which) {
                CAPTURE(ch.w);
                CAPTURE(ch.h);
                CAPTURE(which);
                fixture f;
                const presentation_off restore;
                REQUIRE(get_renderer().set_logical_presentation(51, 100, sdlpp::logical_presentation::letterbox));
                f.first("A", RED);
                switch (which) {
                    case 0: (void) f.change(melt{}); break;
                    case 1: (void) f.change(wipe{.direction = transition_direction::right}); break;
                    default: (void) f.change(slide{.direction = transition_direction::left}); break;
                }
                REQUIRE(get_renderer().set_logical_presentation(ch.w, ch.h, ch.mode));
                const presented p = presented::now();
                for (int i = 0; i < 3; ++i) {
                    const image shot = fixture::shot();       // nothing refused
                    if (which == 0) {
                        int seams = 0;
                        int bottom = 99;
                        while (bottom > 0 && !p.inside(50, bottom)) {
                            --bottom;
                        }
                        for (int x = 0; x < 100; ++x) {
                            seams += p.inside(x, bottom) && at(shot, x, bottom) == GREEN ? 1 : 0;
                        }
                        CHECK(seams == 0);
                    }
                    f.step(sim_duration{1.0f / 120.0f});
                }
            }
        }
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
