//
// Sprites (sprite_layer_plan.md S6–S9, painter.md RM2 step 2): the owner and its id; each way to
// make one, and what each refuses; the queries, and sprite_frame_at at every boundary; frames from
// two atlases; draw_sprite at a frame index, drawn as draw_picture draws the frame's image; and
// the loud failures: an unknown sprite, a frame out of range, an atlas that went.
//
// Durations are whole binary fractions of a second (0.25 s, 0.5 s, 0.125 s), so every boundary
// lies exactly where the sums put it.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

using namespace neutrino;
using namespace std::chrono_literals;

static_assert(std::is_convertible_v <const sprite&, sprite_id>);
static_assert(!std::is_convertible_v <sprite, sprite_id>);
static_assert(!std::is_constructible_v <sprite_id, sprite>);
static_assert(!std::is_copy_constructible_v <sprite> && !std::is_copy_assignable_v <sprite>);
static_assert(std::is_nothrow_move_constructible_v <sprite> && std::is_nothrow_move_assignable_v <sprite>);
static_assert(!std::is_default_constructible_v <sprite>);

namespace {
    constexpr int target_size = 32;

    constexpr sim_duration quarter{0.25f};
    constexpr sim_duration half{0.5f};
    constexpr sim_duration eighth{0.125f};

    // Picture @p n of a sheet: (n + 2) pixels square, each pixel a colour of its own, the picture's
    // number in blue.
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

    // An uploaded sheet of @p count pictures (picture_image(0) to picture_image(count - 1)), each held
    // by @p pivot; nearest-filtered so scaled pixels keep their colour.
    atlas make_sheet(int count, anchor pivot = anchor::top_left) {
        image_bank bank;
        for (int n = 0; n < count; ++n) {
            bank.entries.push_back({picture_image(n), static_cast <std::uint32_t>(n), pivot});
        }
        return atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // A one-picture atlas of a single colour.
    atlas make_solid(color c, dim size = {3, 3}) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, c);
            }
        }
        return atlas::create(build_atlas(std::move(b).build()), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // A target to draw into, cleared to black; frame() reads it back.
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
            renderer_target_scope m_scope; // after m_texture: unbinds before it is destroyed
    };

    image drawn(const std::function <void()>& draw) {
        const target t;
        draw();
        return t.frame();
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool same_rgb(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    int lit_count(const image& frame) {
        int n = 0;
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                n += same_rgb(at(frame, x, y), colors::black) ? 0 : 1;
            }
        }
        return n;
    }

    bool same_frames(const image& a, const image& b) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }

    bool known(sprite_id id) {
        try {
            (void) get_sprite_properties(id);
            return true;
        } catch (const std::runtime_error&) {
            return false;
        }
    }
}

TEST_SUITE("neutrino::video sprite") {
    TEST_CASE("the owner: its id names the sprite while it lives, and the sprite goes with it") {
        test::test_application app("sprite owner");
        const atlas sheet = make_sheet(3);

        sprite first = sprite::create(sheet.address(0));
        const sprite_id first_id = first;
        CHECK(first_id.valid());
        CHECK(known(first_id));

        sprite second = sprite::create(sheet.address(1));
        CHECK(static_cast <sprite_id>(second) != first_id);

        // A move takes the sprite along; the one moved from holds none.
        sprite moved = std::move(first);
        CHECK(static_cast <sprite_id>(moved) == first_id);
        CHECK_FALSE(static_cast <sprite_id>(first).valid()); // NOLINT(bugprone-use-after-move)
        CHECK(known(first_id));

        // A move onto itself keeps the sprite.
        sprite& same = moved;
        moved = std::move(same);
        CHECK(static_cast <sprite_id>(moved) == first_id);
        CHECK(known(first_id));

        // An assignment unregisters the sprite assigned over.
        const sprite_id second_id = second;
        second = std::move(moved);
        CHECK_FALSE(known(second_id));
        CHECK(static_cast <sprite_id>(second) == first_id);
        CHECK(known(first_id));

        sprite_id gone;
        {
            const sprite scoped = sprite::create(sheet.address(2));
            gone = scoped;
            CHECK(known(gone));
        }
        CHECK_FALSE(known(gone));
    }

    TEST_CASE("without an application, no sprite is made or queried") {
        const atlas_address none{atlas_id{}, 0};
        const std::array frames{sprite_frame{none, quarter}};
        CHECK_THROWS_WITH((void) sprite::create(none), doctest::Contains("is the application ready"));
        CHECK_THROWS_WITH((void) sprite::create(frames, sprite_loop::loop), doctest::Contains("is the application ready"));
        CHECK_THROWS_WITH((void) sprite::create(none, 1, quarter, sprite_loop::loop),
                          doctest::Contains("is the application ready"));
        sprite_builder b;
        CHECK_THROWS_WITH(b.frame(none, quarter), doctest::Contains("is the application ready"));
        CHECK_THROWS_WITH(b.frames(none, 1, quarter), doctest::Contains("is the application ready"));
        CHECK_THROWS_WITH((void) get_sprite_properties(sprite_id{}), doctest::Contains("is the application ready"));
        CHECK_THROWS_WITH(draw_sprite(point{0, 0}, sprite_id{}, 0), doctest::Contains("is the application ready"));
    }

    TEST_CASE("a sprite that goes after the application is torn down has nothing to unregister") {
        std::optional <sprite> outlives;
        {
            test::test_application app("sprite outlives");
            const atlas sheet = make_sheet(1);
            outlives = sprite::create(sheet.address(0));
        }
        CHECK_NOTHROW(outlives.reset());
    }

    TEST_CASE("create from frames: in their order, with their durations and loop mode") {
        test::test_application app("sprite from frames");
        const atlas sheet = make_sheet(3, anchor::centre);
        const std::array frames{
            sprite_frame{sheet.address(2), quarter},
            sprite_frame{sheet.address(0), half},
            sprite_frame{sheet.address(1), eighth}
        };
        const sprite s = sprite::create(frames, sprite_loop::once);

        const sprite_properties p = get_sprite_properties(s);
        CHECK(p.frame_count == 3);
        CHECK(p.loop == sprite_loop::once);
        CHECK(p.duration == sim_duration{0.875f});

        const std::array <std::size_t, 3> pictures{2, 0, 1};
        for (std::size_t i = 0; i < 3; ++i) {
            CAPTURE(i);
            const sprite_frame_properties f = get_sprite_frame_properties(s, i);
            CHECK(f.image.atlas == static_cast <atlas_id>(sheet));
            CHECK(f.image.picture_idx == pictures[i]);
            CHECK(f.duration == frames[i].duration);
            const int side = static_cast <int>(pictures[i]) + 2;
            CHECK(f.rect == rect{0, 0, side, side});
            CHECK(f.pivot.x == doctest::Approx(side / 2.0));
            CHECK(f.pivot.y == doctest::Approx(side / 2.0));
        }
    }

    TEST_CASE("create of a run: consecutive pictures of one atlas, one duration each") {
        test::test_application app("sprite run");
        const atlas sheet = make_sheet(6);

        const sprite s = sprite::create(sheet.address(2), 3, quarter, sprite_loop::loop);
        const sprite_properties p = get_sprite_properties(s);
        CHECK(p.frame_count == 3);
        CHECK(p.loop == sprite_loop::loop);
        CHECK(p.duration == sim_duration{0.75f});
        for (std::size_t i = 0; i < 3; ++i) {
            CAPTURE(i);
            const sprite_frame_properties f = get_sprite_frame_properties(s, i);
            CHECK(f.image.picture_idx == 2 + i);
            CHECK(f.duration == quarter);
        }

        // Up to the very last picture.
        const sprite to_last = sprite::create(sheet.address(3), 3, 80ms, sprite_loop::once);
        CHECK(get_sprite_frame_properties(to_last, 2).image.picture_idx == 5);
        CHECK(get_sprite_frame_properties(to_last, 0).duration == sim_duration{80ms});
    }

    TEST_CASE("a still: one frame that lasts forever") {
        test::test_application app("sprite still");
        const atlas sheet = make_sheet(2, anchor::bottom_right);
        const sprite still = sprite::create(sheet.address(1));

        const sprite_properties p = get_sprite_properties(still);
        CHECK(p.frame_count == 1);
        CHECK(p.loop == sprite_loop::loop);
        CHECK(std::isinf(p.duration.count()));
        CHECK(p.duration.count() > 0.0f);

        const sprite_frame_properties f = get_sprite_frame_properties(still, 0);
        CHECK(f.image.picture_idx == 1);
        CHECK(std::isinf(f.duration.count()));
        CHECK(f.rect == rect{0, 0, 3, 3});
        CHECK(f.pivot.x == doctest::Approx(3.0));
        CHECK(f.pivot.y == doctest::Approx(3.0));

        CHECK(sprite_frame_at(still, sim_duration{0.0f}) == 0);
        CHECK(sprite_frame_at(still, sim_duration{1.0e30f}) == 0);
        CHECK(sprite_frame_at(still, sim_duration{std::numeric_limits <float>::max()}) == 0);
    }

    TEST_CASE("the builder: frames and runs in the order added, looping unless told otherwise") {
        test::test_application app("sprite builder");
        const atlas sheet = make_sheet(6);

        sprite_builder b;
        b.frame(sheet.address(3), half).frames(sheet.address(0), 2, quarter).frame(sheet.address(5), eighth);
        const sprite s = std::move(b).build();
        const sprite_properties p = get_sprite_properties(s);
        CHECK(p.frame_count == 4);
        CHECK(p.loop == sprite_loop::loop);
        CHECK(p.duration == sim_duration{1.125f});
        const std::array <std::size_t, 4> pictures{3, 0, 1, 5};
        const std::array durations{half, quarter, quarter, eighth};
        for (std::size_t i = 0; i < 4; ++i) {
            CAPTURE(i);
            const sprite_frame_properties f = get_sprite_frame_properties(s, i);
            CHECK(f.image.picture_idx == pictures[i]);
            CHECK(f.duration == durations[i]);
        }

        sprite_builder once;
        once.frame(sheet.address(4), 120ms).loop(sprite_loop::once);
        const sprite o = std::move(once).build();
        CHECK(get_sprite_properties(o).loop == sprite_loop::once);
        CHECK(get_sprite_properties(o).duration == sim_duration{120ms});
    }

    TEST_CASE("the checks: a sprite needs frames, and each a finite, positive duration and a picture") {
        test::test_application app("sprite checks");
        const atlas sheet = make_sheet(6);
        const sprite_frame good{sheet.address(0), quarter};

        SUBCASE("no frames") {
            CHECK_THROWS_WITH((void) sprite::create(std::span <const sprite_frame>{}, sprite_loop::loop),
                              doctest::Contains("at least one frame"));
            CHECK_THROWS_WITH((void) sprite_builder{}.build(), doctest::Contains("none was added"));
        }

        SUBCASE("a duration that is not finite and positive") {
            for (const float bad : {0.0f, -0.25f, std::numeric_limits <float>::infinity(),
                                    std::numeric_limits <float>::quiet_NaN()}) {
                CAPTURE(bad);
                const std::array frames{good, sprite_frame{sheet.address(1), sim_duration{bad}}};
                CHECK_THROWS_WITH((void) sprite::create(frames, sprite_loop::loop),
                                  doctest::Contains("Frame 1 of the sprite lasts"));
                CHECK_THROWS_WITH((void) sprite::create(sheet.address(0), 2, sim_duration{bad}, sprite_loop::loop),
                                  doctest::Contains("finite, positive"));
                sprite_builder b;
                CHECK_THROWS_WITH(b.frame(sheet.address(0), sim_duration{bad}), doctest::Contains("finite, positive"));
                CHECK_THROWS_WITH(b.frames(sheet.address(0), 2, sim_duration{bad}),
                                  doctest::Contains("finite, positive"));
            }
        }

        SUBCASE("an image that is not a picture of an uploaded atlas") {
            std::optional <atlas> other = make_sheet(1);
            const atlas_address of_gone = other->address(0);
            other.reset();
            for (const atlas_address& bad : {atlas_address{sheet, 6}, of_gone, atlas_address{atlas_id{}, 0}}) {
                const std::array frames{good, sprite_frame{bad, quarter}};
                CHECK_THROWS_WITH((void) sprite::create(frames, sprite_loop::loop),
                                  doctest::Contains("not a picture of an uploaded atlas"));
                CHECK_THROWS_WITH((void) sprite::create(bad), doctest::Contains("not a picture of an uploaded atlas"));
                sprite_builder b;
                CHECK_THROWS_WITH(b.frame(bad, quarter), doctest::Contains("not a picture of an uploaded atlas"));
            }
            CHECK_THROWS_WITH((void) sprite::create(of_gone, 1, quarter, sprite_loop::loop),
                              doctest::Contains("not a picture of an uploaded atlas"));
            sprite_builder b;
            CHECK_THROWS_WITH(b.frames(of_gone, 1, quarter), doctest::Contains("not a picture of an uploaded atlas"));
        }

        SUBCASE("a run of no pictures, or past the atlas's last") {
            CHECK_THROWS_WITH((void) sprite::create(sheet.address(0), 0, quarter, sprite_loop::loop),
                              doctest::Contains("at least one picture"));
            CHECK_THROWS_WITH((void) sprite::create(sheet.address(4), 3, quarter, sprite_loop::loop),
                              doctest::Contains("runs past its last"));
            CHECK_THROWS_WITH((void) sprite::create(atlas_address{sheet, 6}, 1, quarter, sprite_loop::loop),
                              doctest::Contains("runs past its last"));
            CHECK_THROWS_WITH((void) sprite::create(sheet.address(1), std::numeric_limits <std::size_t>::max(), quarter,
                                                    sprite_loop::loop),
                              doctest::Contains("runs past its last"));
            sprite_builder b;
            CHECK_THROWS_WITH(b.frames(sheet.address(0), 0, quarter), doctest::Contains("at least one picture"));
            CHECK_THROWS_WITH(b.frames(sheet.address(5), 2, quarter), doctest::Contains("runs past its last"));
        }

        SUBCASE("a frame that counts for nothing: its duration lost in the sum, or the sum past a float") {
            constexpr float most = std::numeric_limits <float>::max();
            CHECK_THROWS_WITH((void) sprite::create(sheet.address(0), 3, sim_duration{most}, sprite_loop::loop),
                              doctest::Contains("Frame 1 of the sprite ends at"));
            const std::array lost{
                sprite_frame{sheet.address(0), sim_duration{1.0f}},
                sprite_frame{sheet.address(1), sim_duration{1.0e-9f}},
                sprite_frame{sheet.address(2), sim_duration{1.0f}}
            };
            CHECK_THROWS_WITH((void) sprite::create(lost, sprite_loop::loop),
                              doctest::Contains("Frame 1 of the sprite ends at"));
            // The last frame of a sprite played once counts for nothing too: refused alike.
            const std::array last_lost{lost[0], lost[1]};
            CHECK_THROWS_WITH((void) sprite::create(last_lost, sprite_loop::once), doctest::Contains("lost in their sum"));
            sprite_builder b;
            b.frame(sheet.address(0), sim_duration{most}).frame(sheet.address(1), sim_duration{most});
            CHECK_THROWS_WITH((void) std::move(b).build(), doctest::Contains("past what a duration holds"));
            // The largest that still adds up is taken.
            CHECK_NOTHROW((void) sprite::create(sheet.address(0), 1, sim_duration{most}, sprite_loop::loop));
        }

        SUBCASE("a loop mode that is not a sprite_loop") {
            const auto bad = static_cast <sprite_loop>(2);
            const std::array frames{good};
            CHECK_THROWS_WITH((void) sprite::create(frames, bad), doctest::Contains("unknown sprite_loop"));
            CHECK_THROWS_WITH((void) sprite::create(sheet.address(0), 2, quarter, bad),
                              doctest::Contains("unknown sprite_loop"));
            sprite_builder b;
            b.frame(sheet.address(0), quarter).loop(bad);
            CHECK_THROWS_WITH((void) std::move(b).build(), doctest::Contains("unknown sprite_loop"));
        }

        SUBCASE("a builder keeps only the frames it took") {
            sprite_builder b;
            b.frame(sheet.address(2), quarter);
            CHECK_THROWS(b.frame(sheet.address(3), sim_duration{0.0f}));
            CHECK_THROWS(b.frames(sheet.address(5), 2, quarter));
            b.frame(sheet.address(4), half);
            const sprite s = std::move(b).build();
            CHECK(get_sprite_properties(s).frame_count == 2);
            CHECK(get_sprite_frame_properties(s, 1).image.picture_idx == 4);
        }
    }

    TEST_CASE("sprite_frame_at: a frame from its start up to its end, at every boundary") {
        test::test_application app("sprite_frame_at");
        const atlas sheet = make_sheet(5);
        const std::array frames{
            sprite_frame{sheet.address(0), quarter},
            sprite_frame{sheet.address(1), half},
            sprite_frame{sheet.address(2), eighth}
        }; // ends at 0.25, 0.75 and 0.875
        const auto just_before = [](float t) { return sim_duration{std::nextafter(t, 0.0f)}; };

        SUBCASE("a looping sprite starts again at its duration") {
            const sprite s = sprite::create(frames, sprite_loop::loop);
            CHECK(sprite_frame_at(s, sim_duration{0.0f}) == 0);
            CHECK(sprite_frame_at(s, just_before(0.25f)) == 0);
            CHECK(sprite_frame_at(s, sim_duration{0.25f}) == 1);
            CHECK(sprite_frame_at(s, just_before(0.75f)) == 1);
            CHECK(sprite_frame_at(s, sim_duration{0.75f}) == 2);
            CHECK(sprite_frame_at(s, just_before(0.875f)) == 2);
            CHECK(sprite_frame_at(s, sim_duration{0.875f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{0.875f + 0.25f}) == 1);
            CHECK(sprite_frame_at(s, sim_duration{0.875f + 0.75f}) == 2);
            CHECK(sprite_frame_at(s, sim_duration{1.75f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{875.0f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{875.5f}) == 1);
        }

        SUBCASE("a sprite played once stays on its last frame") {
            const sprite s = sprite::create(frames, sprite_loop::once);
            CHECK(sprite_frame_at(s, sim_duration{0.0f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{0.25f}) == 1);
            CHECK(sprite_frame_at(s, just_before(0.75f)) == 1);
            CHECK(sprite_frame_at(s, sim_duration{0.75f}) == 2);
            CHECK(sprite_frame_at(s, just_before(0.875f)) == 2);
            CHECK(sprite_frame_at(s, sim_duration{0.875f}) == 2);
            CHECK(sprite_frame_at(s, sim_duration{1.125f}) == 2);
            CHECK(sprite_frame_at(s, sim_duration{1.0e30f}) == 2);
        }

        SUBCASE("the duration reported is where a looping sprite starts again, at durations of no exact binary value") {
            // 100 ms is no binary fraction: five of them add up to the float 0.5, which a clock adding
            // 0.1f five times reaches too.
            const sprite s = sprite::create(sheet.address(0), 5, 100ms, sprite_loop::loop);
            const sim_duration duration = get_sprite_properties(s).duration;
            CHECK(sprite_frame_at(s, duration) == 0);
            CHECK(sprite_frame_at(s, sim_duration{std::nextafter(duration.count(), 0.0f)}) == 4);
            sim_duration clock{0.0f};
            for (std::size_t step = 0; step <= 5; ++step) {
                CAPTURE(step);
                CHECK(sprite_frame_at(s, clock) == step % 5);
                clock += sim_duration{100ms};
            }
        }

        SUBCASE("one frame shows at any time") {
            const sprite s = sprite::create(sheet.address(1), 1, half, sprite_loop::loop);
            CHECK(sprite_frame_at(s, sim_duration{0.0f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{0.5f}) == 0);
            CHECK(sprite_frame_at(s, sim_duration{12.25f}) == 0);
        }

        SUBCASE("a time that is negative or not finite is refused") {
            const sprite s = sprite::create(frames, sprite_loop::loop);
            for (const float bad : {-0.25f, -std::numeric_limits <float>::min(), std::numeric_limits <float>::infinity(),
                                    -std::numeric_limits <float>::infinity(), std::numeric_limits <float>::quiet_NaN()}) {
                CAPTURE(bad);
                CHECK_THROWS_WITH((void) sprite_frame_at(s, sim_duration{bad}), doctest::Contains("not negative"));
            }
        }
    }

    TEST_CASE("the queries refuse an unknown sprite and a frame out of range") {
        test::test_application app("sprite queries refuse");
        const atlas sheet = make_sheet(3);
        const sprite s = sprite::create(sheet.address(0), 3, quarter, sprite_loop::loop);

        CHECK_THROWS_WITH((void) get_sprite_properties(sprite_id{}), doctest::Contains("not found"));
        CHECK_THROWS_WITH((void) get_sprite_frame_properties(sprite_id{}, 0), doctest::Contains("not found"));
        CHECK_THROWS_WITH((void) sprite_frame_at(sprite_id{}, quarter), doctest::Contains("not found"));
        CHECK_THROWS_WITH((void) get_sprite_frame_properties(s, 3), doctest::Contains("out of range"));
        CHECK_NOTHROW((void) get_sprite_frame_properties(s, 2));

        sprite_id gone;
        {
            const sprite scoped = sprite::create(sheet.address(1));
            gone = scoped;
        }
        CHECK_THROWS_WITH((void) get_sprite_properties(gone), doctest::Contains("not found"));
    }

    TEST_CASE("draw_sprite draws a frame as draw_picture draws its image") {
        test::test_application app("draw_sprite at a frame");
        const atlas sheet = make_sheet(3, anchor::centre);
        const sprite s = sprite::create(sheet.address(0), 3, quarter, sprite_loop::loop);

        const std::array params{
            quad_params{},
            quad_params{.scale = 2.0f},
            quad_params{.flip = flip_mode::horizontal},
            quad_params{.pivot = anchor::top_left},
            quad_params{.rotation_degrees = 90.0f},
            quad_params{.tint = color{255, 128, 64, 255}},
            quad_params{.crop = insets{1, 0, 0, 1}}
        };
        for (std::size_t frame = 0; frame < 3; ++frame) {
            for (std::size_t k = 0; k < params.size(); ++k) {
                CAPTURE(frame);
                CAPTURE(k);
                const atlas_address picture = sheet.address(frame);
                const image by_sprite = drawn([&] { draw_sprite(point{12, 12}, s, frame, params[k]); });
                const image by_picture = drawn([&] { draw_picture(point{12, 12}, picture, params[k]); });
                CHECK(lit_count(by_sprite) > 0);
                CHECK(same_frames(by_sprite, by_picture));

                const image at_render = drawn([&] { draw_sprite(render_pos{12.0f, 12.0f}, s, frame, params[k]); });
                const image picture_at_render = drawn([&] {
                    draw_picture(render_pos{12.0f, 12.0f}, picture, params[k]);
                });
                CHECK(same_frames(at_render, picture_at_render));
            }
        }

        // Frames differ: each draws its own picture.
        const image f0 = drawn([&] { draw_sprite(point{12, 12}, s, 0); });
        const image f2 = drawn([&] { draw_sprite(point{12, 12}, s, 2); });
        CHECK(lit_count(f0) == 4);
        CHECK(lit_count(f2) == 16);
    }

    TEST_CASE("a sprite's frames may lie in different atlases") {
        test::test_application app("sprite two atlases");
        const atlas red = make_solid(color{255, 0, 0, 255});
        const atlas green = make_solid(color{0, 255, 0, 255});
        const std::array frames{sprite_frame{red.address(0), quarter}, sprite_frame{green.address(0), quarter}};
        const sprite s = sprite::create(frames, sprite_loop::loop);

        const image first = drawn([&] { draw_sprite(point{4, 4}, s, 0); });
        const image second = drawn([&] { draw_sprite(point{4, 4}, s, 1); });
        CHECK(same_rgb(at(first, 5, 5), color{255, 0, 0, 255}));
        CHECK(same_rgb(at(second, 5, 5), color{0, 255, 0, 255}));
        CHECK(lit_count(first) == 9);
        CHECK(lit_count(second) == 9);
        CHECK(get_sprite_frame_properties(s, 1).image.atlas == static_cast <atlas_id>(green));
    }

    TEST_CASE("draw_sprite fails loudly: an unknown sprite, a frame out of range, an atlas that went") {
        test::test_application app("draw_sprite fails");
        std::optional <atlas> sheet = make_sheet(2);
        const sprite s = sprite::create(sheet->address(0), 2, quarter, sprite_loop::loop);
        const target t;

        CHECK_THROWS_WITH(draw_sprite(point{0, 0}, s, 2), doctest::Contains("out of range"));
        CHECK_THROWS_WITH(draw_sprite(render_pos{0.0f, 0.0f}, s, 2), doctest::Contains("out of range"));
        CHECK_THROWS_WITH(draw_sprite(point{0, 0}, sprite_id{}, 0), doctest::Contains("not found"));
        CHECK_NOTHROW(draw_sprite(point{0, 0}, s, 1));

        // The sprite holds addresses: its atlas going leaves it, and its timing, but not its images.
        sheet.reset();
        CHECK_THROWS_WITH(draw_sprite(point{0, 0}, s, 0), doctest::Contains("does not exist"));
        CHECK_THROWS_WITH(draw_sprite(render_pos{0.0f, 0.0f}, s, 1), doctest::Contains("does not exist"));
        CHECK_THROWS_WITH((void) get_sprite_frame_properties(s, 0), doctest::Contains("does not exist"));
        CHECK(get_sprite_properties(s).frame_count == 2);
        CHECK(sprite_frame_at(s, quarter) == 1);
    }

    TEST_CASE("a sprite id outlives its application: unknown to the next, and its owner leaves the next's alone") {
        std::optional <sprite> old;
        sprite_id old_id;
        {
            test::test_application app("sprite first application");
            const atlas sheet = make_sheet(1);
            old = sprite::create(sheet.address(0));
            old_id = *old;
        }
        test::test_application app("sprite second application");
        const atlas sheet = make_sheet(1);
        const sprite current = sprite::create(sheet.address(0));
        CHECK(static_cast <sprite_id>(current) != old_id);
        CHECK_THROWS_WITH((void) get_sprite_properties(old_id), doctest::Contains("not found"));
        old.reset();
        CHECK(known(current));
    }
}
