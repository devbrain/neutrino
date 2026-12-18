#include <doctest/doctest.h>

#include <neutrino/video/sprite/sprite_cache.hh>
#include <neutrino/video/sprite/sprite_def.hh>

#include "test_application.hh"
#include "video/test_images.hh"

#include <sdlpp/video/surface.hh>

#include <utility>
#include <vector>

using namespace neutrino;
using namespace neutrino::test;

namespace {
    // A size x size image sliced into a 16px grid, with two clips over frames 0 and 1.
    sprite_def grid_def(unsigned size) {
        sprite_def d;
        d.image = bmp_image(size, size);
        d.grid = sprite_grid{16, 16, 0, 0, 0, 0, sprite_origin_rule::bottom_center};
        d.clips = {
            sprite_clip_def{"idle",
                            {sprite_frame_def{"0", sprite_animation_duration{100.0f}, flip_mode::none}},
                            true},
            sprite_clip_def{"walk",
                            {sprite_frame_def{"1", sprite_animation_duration{90.0f}, flip_mode::none}},
                            true},
        };
        return d;
    }
}

TEST_SUITE("neutrino::video sprite_cache") {
    TEST_CASE("identical defs share one set; distinct content builds a new one") {
        neutrino::test::test_application app("sprite_cache share");
        sprite_cache cache;

        const sprite_def d = grid_def(64);
        const sprite_set_handle a = cache.acquire(d);
        const sprite_set_handle b = cache.acquire(d); // same content -> shared
        REQUIRE(a.valid());
        CHECK(a.clip("idle").has_value());
        CHECK(cache.resident_count() == 1);

        const sprite_set_handle c = cache.acquire(grid_def(32)); // different image -> distinct
        CHECK(cache.resident_count() == 2);
    }

    TEST_CASE("a lease copy keeps the set resident; the last drop cools it") {
        neutrino::test::test_application app("sprite_cache lease");
        sprite_cache cache;

        {
            const sprite_set_handle outer = cache.acquire(grid_def(64));
            CHECK(cache.resident_count() == 1);
            CHECK(cache.cold_count() == 0);
            {
                const sprite_set_handle inner = outer; // copy -> retain
                CHECK(inner.clip("walk").has_value());
            }                                          // inner drops -> release (outer still holds)
            CHECK(cache.cold_count() == 0);            // not cold: outer keeps it
        }                                              // outer drops -> refcount 0 -> cold
        CHECK(cache.cold_count() == 1);
    }

    TEST_CASE("re-acquiring a cold set resurrects it") {
        neutrino::test::test_application app("sprite_cache resurrect");
        sprite_cache cache;

        const sprite_def d = grid_def(64);
        { const sprite_set_handle h = cache.acquire(d); } // -> cold
        CHECK(cache.cold_count() == 1);

        const sprite_set_handle again = cache.acquire(d); // resurrect from cold
        CHECK(cache.cold_count() == 0);
        CHECK(cache.resident_count() == 1);
        CHECK(again.clip("idle").has_value());
    }

    TEST_CASE("a move transfers the lease without touching the refcount") {
        neutrino::test::test_application app("sprite_cache move");
        sprite_cache cache;

        sprite_set_handle a = cache.acquire(grid_def(64));
        CHECK(cache.resident_count() == 1);
        const sprite_set_handle b = std::move(a);
        CHECK_FALSE(a.valid());
        CHECK(b.valid());
        CHECK(cache.cold_count() == 0); // still one live ref (b), not cold
    }

    TEST_CASE("overflowing the cold pool evicts the LRU set") {
        neutrino::test::test_application app("sprite_cache evict");
        sprite_cache cache(1); // cold budget of one

        { const sprite_set_handle a = cache.acquire(grid_def(64)); } // a -> cold
        CHECK(cache.cold_count() == 1);

        { const sprite_set_handle b = cache.acquire(grid_def(32)); } // b -> cold, overflow evicts a
        CHECK(cache.cold_count() == 1);
        CHECK(cache.resident_count() == 1);
    }

    TEST_CASE("application-level get_sprite_cache and acquire_sprite helper") {
        neutrino::test::test_application app("global sprite cache");

        auto& cache = neutrino::get_sprite_cache();
        CHECK(cache.resident_count() == 0);

        sprite_set_handle a = neutrino::acquire_sprite(grid_def(64));
        REQUIRE(a.valid());
        CHECK(cache.resident_count() == 1);

        sprite_set_handle b = neutrino::acquire_sprite(grid_def(64));
        REQUIRE(b.valid());
        CHECK(cache.resident_count() == 1); // Content shared in engine cache
    }

    TEST_CASE("sprite_set_handle safely outlives sprite_cache") {
        neutrino::test::test_application app("handle outlives cache");

        sprite_set_handle leaked_handle;

        {
            sprite_cache local_cache;
            leaked_handle = local_cache.acquire(grid_def(64));
            REQUIRE(leaked_handle.valid());
            CHECK(local_cache.resident_count() == 1);
        } // local_cache is destroyed here before leaked_handle

        // Handle detects that owner cache has expired
        CHECK_FALSE(leaked_handle.valid());
        CHECK_FALSE(leaked_handle.clip("idle").has_value());
        CHECK_FALSE(leaked_handle.visual("0").has_value());

        // Destruction of leaked_handle at function exit must not crash or UAF
    }
}
