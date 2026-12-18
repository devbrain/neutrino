//
// Sprite instances (sprite_layer_plan.md S10–S14, painter.md RM2 step 3): a sprite playing,
// advanced by the game. Leftover time carried over many ticks; several frames in one advance;
// loop against once, where a loop never finishes; the flags; a start past the end; switching by
// assignment; copies; a still; the time kept in the cycle; draw_sprite of an instance; and the
// loud failures: a dead sprite, a time out of bounds.
//
// Durations are whole binary fractions of a second, so every boundary lies exactly where the sums
// put it; the 70 Hz case uses a tick that is no binary fraction on purpose.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

using namespace neutrino;
using namespace std::chrono_literals;

static_assert(std::is_copy_constructible_v <sprite_instance> && std::is_copy_assignable_v <sprite_instance>);
static_assert(!std::is_default_constructible_v <sprite_instance>);
static_assert(!std::is_convertible_v <sprite_id, sprite_instance>); // explicit: a sprite is not an instance
static_assert(std::is_constructible_v <sprite_instance, const sprite&>);
static_assert(!std::is_constructible_v <sprite_instance, sprite>); // not of a sprite about to go

namespace {
    constexpr int target_size = 32;

    constexpr sim_duration quarter{0.25f};
    constexpr sim_duration half{0.5f};
    constexpr sim_duration eighth{0.125f};

    // Picture n: (n + 2) pixels square, the picture's number in blue.
    image picture_image(int n) {
        const int side = n + 2;
        auto b = rgba_image_builder(dim{side, side});
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                b.set(x, y, color{static_cast <std::uint8_t>(40 + 30 * x), static_cast <std::uint8_t>(40 + 30 * y),
                                  static_cast <std::uint8_t>(100 + 20 * n), 255});
            }
        }
        return std::move(b).build();
    }

    atlas make_sheet(int count) {
        image_bank bank;
        for (int n = 0; n < count; ++n) {
            bank.entries.push_back({picture_image(n), static_cast <std::uint32_t>(n), anchor::centre});
        }
        return atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // Three frames of 0.25, 0.5 and 0.125 s: they end at 0.25, 0.75 and 0.875.
    sprite three_frames(const atlas& sheet, sprite_loop loop) {
        const std::array frames{
            sprite_frame{sheet.address(0), quarter},
            sprite_frame{sheet.address(1), half},
            sprite_frame{sheet.address(2), eighth}
        };
        return sprite::create(frames, loop);
    }

    class target {
        public:
            target()
                : m_texture(make()), m_scope(m_texture.bind(colors::black)) {
            }

            [[nodiscard]] image frame() const {
                return get_renderer().read_pixels().value();
            }

        private:
            [[nodiscard]] static texture make() {
                auto t = texture::create(dim{target_size, target_size}, texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            texture m_texture;
            renderer_target_scope m_scope;
    };

    image drawn(const std::function <void()>& draw) {
        const target t;
        draw();
        return t.frame();
    }

    bool same_frames(const image& a, const image& b) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const auto p = a.get_pixel(x, y);
                const auto q = b.get_pixel(x, y);
                REQUIRE(p.has_value());
                REQUIRE(q.has_value());
                if (p->r != q->r || p->g != q->g || p->b != q->b || p->a != q->a) {
                    return false;
                }
            }
        }
        return true;
    }

    int lit_count(const image& frame) {
        int n = 0;
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const auto p = frame.get_pixel(x, y);
                REQUIRE(p.has_value());
                n += (p->r != 0 || p->g != 0 || p->b != 0) ? 1 : 0;
            }
        }
        return n;
    }
}

TEST_SUITE("neutrino::video sprite_instance") {
    TEST_CASE("a new instance shows the frame at its start") {
        test::test_application app("sprite_instance start");
        const atlas sheet = make_sheet(3);
        const sprite s = three_frames(sheet, sprite_loop::loop);

        const sprite_instance at_start{s};
        CHECK(at_start.sprite() == static_cast <sprite_id>(s));
        CHECK(at_start.frame() == 0);
        CHECK(at_start.elapsed() == sim_duration{0.0f});
        CHECK_FALSE(at_start.frame_changed());
        CHECK_FALSE(at_start.looped());
        CHECK_FALSE(at_start.finished());

        const sprite_instance later{s, sim_duration{0.75f}};
        CHECK(later.frame() == 2);
        CHECK(later.elapsed() == sim_duration{0.75f});
    }

    TEST_CASE("leftover time carries over many ticks, and one advance may pass several frames") {
        test::test_application app("sprite_instance ticks");
        const atlas sheet = make_sheet(3);
        const sprite s = three_frames(sheet, sprite_loop::loop);

        SUBCASE("ticks shorter than a frame add up to its end") {
            sprite_instance i{s};
            const sim_duration tick{1.0f / 16.0f}; // four ticks to the first frame's end
            for (int n = 1; n <= 3; ++n) {
                CAPTURE(n);
                CHECK(i.advance(tick) == sprite_event::none);
                CHECK(i.frame() == 0);
            }
            CHECK(i.advance(tick) == sprite_event::frame_changed);
            CHECK(i.frame() == 1);
            CHECK(i.elapsed() == quarter);
            for (int n = 1; n <= 7; ++n) {
                CAPTURE(n);
                CHECK(i.advance(tick) == sprite_event::none);
            }
            CHECK(i.advance(tick) == sprite_event::frame_changed);
            CHECK(i.frame() == 2);
        }

        SUBCASE("a tick that is no binary fraction: 70 Hz, four ticks a frame, for a long run") {
            const sim_duration tick{1.0f / 70.0f};
            const sprite four_ticks = sprite::create(sheet.address(0), 3, 4 * tick, sprite_loop::loop);
            sprite_instance i{four_ticks};
            std::size_t changes = 0;
            std::size_t loops = 0;
            for (int n = 1; n <= 70 * 60 * 10; ++n) { // ten minutes
                const sprite_event e = i.advance(tick);
                changes += has(e, sprite_event::frame_changed) ? 1 : 0;
                loops += has(e, sprite_event::looped) ? 1 : 0;
            }
            // Ten minutes at 70 Hz is 42000 ticks: 10500 frames shown, 3500 cycles. The time kept in
            // the cycle stays small, so a rounding may shift a boundary by a tick but never drifts.
            CHECK(static_cast <double>(changes) == doctest::Approx(10500.0).epsilon(0.001));
            CHECK(static_cast <double>(loops) == doctest::Approx(3500.0).epsilon(0.001));
            CHECK(i.elapsed() < get_sprite_properties(four_ticks).duration);
        }

        SUBCASE("several frames in one advance") {
            sprite_instance i{s};
            CHECK(i.advance(sim_duration{0.8f}) == sprite_event::frame_changed);
            CHECK(i.frame() == 2);
            CHECK(i.elapsed() == sim_duration{0.8f});
        }

        SUBCASE("an advance of nothing changes nothing") {
            sprite_instance i{s, quarter};
            CHECK(i.advance(sim_duration{0.0f}) == sprite_event::none);
            CHECK(i.frame() == 1);
            CHECK(i.elapsed() == quarter);
        }
    }

    TEST_CASE("a looping sprite starts again and never finishes") {
        test::test_application app("sprite_instance loop");
        const atlas sheet = make_sheet(3);
        const sprite s = three_frames(sheet, sprite_loop::loop);
        sprite_instance i{s, sim_duration{0.75f}};

        // From frame 2 past the end, into frame 0.
        CHECK(i.advance(eighth) == (sprite_event::looped | sprite_event::frame_changed));
        CHECK(i.frame() == 0);
        CHECK(i.elapsed() == sim_duration{0.0f});
        CHECK(i.looped());
        CHECK(i.frame_changed());
        CHECK_FALSE(i.finished());

        // A whole cycle comes back to the same frame: looped, and no frame changed.
        CHECK(i.advance(sim_duration{0.875f}) == sprite_event::looped);
        CHECK(i.frame() == 0);

        // Many cycles in one advance: looped once, the time in the cycle kept.
        CHECK(i.advance(sim_duration{0.875f * 40.0f + 0.25f}) == (sprite_event::looped | sprite_event::frame_changed));
        CHECK(i.frame() == 1);
        CHECK(i.elapsed() == quarter);

        for (int n = 0; n < 100; ++n) {
            CHECK_FALSE(has(i.advance(eighth), sprite_event::finished));
        }
    }

    TEST_CASE("an advance whose sum is past what a float holds") {
        test::test_application app("sprite_instance past a float");
        const atlas sheet = make_sheet(2);
        const sim_duration each{1.5e38f}; // two frames end at 1.5e38 and 3e38, within a float
        const sim_duration end{3.0e38f};
        const float most = std::numeric_limits <float>::max();

        const sprite looping = sprite::create(sheet.address(0), 2, each, sprite_loop::loop);
        sprite_instance l{looping};
        CHECK(l.advance(sim_duration{2.0e38f}) == sprite_event::frame_changed);
        CHECK(l.frame() == 1);
        // 2e38 + 3e38 is no float: the wrap is taken from the advance's own remainder, 0.
        CHECK(l.advance(end) == sprite_event::looped);
        CHECK(l.elapsed() == sim_duration{2.0e38f});
        CHECK(l.frame() == 1);
        // 2e38 + 2.75e38: the advance's remainder passes the end, and the time wraps from it.
        CHECK(l.advance(sim_duration{2.75e38f}) == sprite_event::looped);
        CHECK(static_cast <double>(l.elapsed().count()) == doctest::Approx(1.75e38));
        CHECK(l.frame() == 1);
        CHECK(has(l.advance(sim_duration{most}), sprite_event::looped));
        CHECK(std::isfinite(l.elapsed().count()));
        CHECK(l.elapsed() < end);

        // The remainder and the time in the cycle sum, rounded, to the duration itself: the time
        // is kept below it, and an advance of nothing does not loop.
        const sprite one = sprite::create(sheet.address(0), 1, sim_duration{0x1.af6a8cp+124f}, sprite_loop::loop);
        sprite_instance r{one, sim_duration{0x1.b4558ep+123f}};
        CHECK(r.advance(sim_duration{0x1.ffffd6p+127f}) == sprite_event::looped);
        CHECK(r.elapsed() < get_sprite_properties(one).duration);
        CHECK(r.advance(sim_duration{0.0f}) == sprite_event::none);

        const sprite once = sprite::create(sheet.address(0), 2, each, sprite_loop::once);
        sprite_instance o{once, sim_duration{2.0e38f}};
        CHECK(o.advance(sim_duration{most}) == sprite_event::finished);
        CHECK(o.elapsed() == end);
        CHECK(o.frame() == 1);
    }

    TEST_CASE("a sprite played once reports its end on the advance that reaches it, then stays") {
        test::test_application app("sprite_instance once");
        const atlas sheet = make_sheet(3);
        const sprite s = three_frames(sheet, sprite_loop::once);
        sprite_instance i{s};

        CHECK(i.advance(sim_duration{0.8f}) == sprite_event::frame_changed);
        CHECK(i.frame() == 2);
        // Reaching the end: finished, on the last frame, the time at the duration.
        CHECK(i.advance(half) == sprite_event::finished);
        CHECK(i.frame() == 2);
        CHECK(i.elapsed() == sim_duration{0.875f});
        CHECK(i.finished());
        CHECK_FALSE(i.looped());
        // Later advances report nothing.
        CHECK(i.advance(half) == sprite_event::none);
        CHECK_FALSE(i.finished());
        CHECK(i.frame() == 2);
        CHECK(i.elapsed() == sim_duration{0.875f});

        // Reaching the end exactly, and passing a frame on the way.
        sprite_instance exact{s, quarter};
        CHECK(exact.advance(sim_duration{0.625f}) == (sprite_event::frame_changed | sprite_event::finished));
        CHECK(exact.frame() == 2);
    }

    TEST_CASE("a start past the end starts again for a loop, and is the end of a sprite played once") {
        test::test_application app("sprite_instance start past the end");
        const atlas sheet = make_sheet(3);

        const sprite looping = three_frames(sheet, sprite_loop::loop);
        sprite_instance l{looping, sim_duration{0.875f * 3.0f + 0.25f}};
        CHECK(l.frame() == 1);
        CHECK(l.elapsed() == quarter);
        CHECK(l.advance(sim_duration{0.0f}) == sprite_event::none); // no loop to report: it started there

        const sprite once = three_frames(sheet, sprite_loop::once);
        for (const sim_duration start : {sim_duration{0.875f}, sim_duration{10.0f}}) {
            CAPTURE(start.count());
            sprite_instance o{once, start};
            CHECK(o.frame() == 2);
            CHECK(o.elapsed() == sim_duration{0.875f});
            CHECK_FALSE(o.finished()); // nothing advanced yet
            CHECK(o.advance(sim_duration{0.0f}) == sprite_event::finished);
            CHECK(o.finished());
            CHECK(o.advance(quarter) == sprite_event::none);
        }
    }

    TEST_CASE("a still never changes frame, loops or finishes") {
        test::test_application app("sprite_instance still");
        const atlas sheet = make_sheet(2);
        const sprite still = sprite::create(sheet.address(1));
        sprite_instance i{still, sim_duration{100.0f}};
        CHECK(i.frame() == 0);
        CHECK(i.elapsed() == sim_duration{100.0f});
        sim_duration expected{100.0f};
        for (const float dt : {0.0f, 0.25f, 1.0e6f}) {
            CAPTURE(dt);
            CHECK(i.advance(sim_duration{dt}) == sprite_event::none);
            expected += sim_duration{dt};
            CHECK(i.elapsed() == expected); // its one cycle never ends: the time since its start
            CHECK(i.frame() == 0);
        }
        // Past what a float holds, its time stops at the largest one.
        const float most = std::numeric_limits <float>::max();
        for (int n = 0; n < 2; ++n) {
            CAPTURE(n);
            CHECK(i.advance(sim_duration{most}) == sprite_event::none);
            CHECK(i.elapsed().count() == most);
            CHECK(i.frame() == 0);
        }
    }

    TEST_CASE("switching is assignment; copies play on their own") {
        test::test_application app("sprite_instance switch");
        const atlas sheet = make_sheet(5);
        const sprite walk = three_frames(sheet, sprite_loop::loop);
        const sprite jump = sprite::create(sheet.address(3), 2, quarter, sprite_loop::once);

        sprite_instance hero{walk};
        (void) hero.advance(sim_duration{0.3f});
        CHECK(hero.frame() == 1);

        // Another sprite, from its start.
        hero = sprite_instance{jump};
        CHECK(hero.sprite() == static_cast <sprite_id>(jump));
        CHECK(hero.frame() == 0);
        CHECK_FALSE(hero.frame_changed()); // the flags are the new instance's

        // Keeping the time: the walk again, where the jump's time puts it.
        (void) hero.advance(sim_duration{0.3f});
        hero = sprite_instance{walk, hero.elapsed()};
        CHECK(hero.elapsed() == sim_duration{0.3f});
        CHECK(hero.frame() == 1);

        // Restarting.
        hero = sprite_instance{hero.sprite()};
        CHECK(hero.frame() == 0);
        CHECK(hero.elapsed() == sim_duration{0.0f});

        // A copy shares the phase, then plays on its own.
        sprite_instance a{walk, sim_duration{0.5f}};
        sprite_instance b = a;
        CHECK(b.frame() == a.frame());
        CHECK(b.elapsed() == a.elapsed());
        (void) b.advance(quarter);
        CHECK(b.frame() == 2);
        CHECK(a.frame() == 1);
        CHECK(a.elapsed() == sim_duration{0.5f});
    }

    TEST_CASE("draw_sprite draws an instance's current frame") {
        test::test_application app("draw_sprite instance");
        const atlas sheet = make_sheet(3);
        const sprite s = three_frames(sheet, sprite_loop::loop);
        sprite_instance i{s};
        const quad_params params{.scale = 2.0f, .flip = flip_mode::horizontal};

        for (std::size_t expected = 0; expected < 3; ++expected) {
            CAPTURE(expected);
            REQUIRE(i.frame() == expected);
            const image by_instance = drawn([&] { draw_sprite(point{12, 12}, i, params); });
            const image by_frame = drawn([&] { draw_sprite(point{12, 12}, s, expected, params); });
            CHECK(lit_count(by_instance) > 0);
            CHECK(same_frames(by_instance, by_frame));
            const image at_render = drawn([&] { draw_sprite(render_pos{12.0f, 12.0f}, i); });
            const image frame_at_render = drawn([&] { draw_sprite(render_pos{12.0f, 12.0f}, s, expected); });
            CHECK(same_frames(at_render, frame_at_render));
            (void) i.advance(expected == 0 ? quarter : half);
        }
        const image f0 = drawn([&] { draw_sprite(point{12, 12}, sprite_instance{s}); });
        CHECK(lit_count(f0) == 4);
    }

    TEST_CASE("the failures: an unknown or dead sprite, a time out of bounds") {
        test::test_application app("sprite_instance failures");
        const atlas sheet = make_sheet(3);
        std::optional <sprite> s = three_frames(sheet, sprite_loop::loop);

        CHECK_THROWS_WITH((void) sprite_instance{sprite_id{}}, doctest::Contains("not found"));
        for (const float bad : {-0.25f, -std::numeric_limits <float>::min(), std::numeric_limits <float>::infinity(),
                                std::numeric_limits <float>::quiet_NaN()}) {
            CAPTURE(bad);
            CHECK_THROWS_WITH((void) sprite_instance(*s, sim_duration{bad}), doctest::Contains("start is finite"));
            sprite_instance i{*s};
            CHECK_THROWS_WITH((void) i.advance(sim_duration{bad}), doctest::Contains("advance is finite"));
            CHECK(i.frame() == 0); // a refused advance changes nothing
            CHECK(i.elapsed() == sim_duration{0.0f});
        }

        sprite_instance i{*s, quarter};
        const sprite_id gone = *s;
        s.reset();
        CHECK_THROWS_WITH((void) sprite_instance{gone}, doctest::Contains("not found"));
        CHECK_THROWS_WITH((void) i.advance(eighth), doctest::Contains("not found"));
        CHECK_THROWS_WITH(draw_sprite(point{0, 0}, i), doctest::Contains("not found"));
        CHECK(i.frame() == 1); // what it showed stays readable
    }

    TEST_CASE("without an application, no instance is made") {
        CHECK_THROWS_WITH((void) sprite_instance{sprite_id{}}, doctest::Contains("is the application ready"));
    }
}
