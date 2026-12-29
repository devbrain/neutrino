//
// Card 49, Shaded Solids: the programs Space cycles, Bas's and Gardhage's solids' frames against
// their programs', 3D_13H's and 3D_LINE's objects, and the solids' polygon fills.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <effects/effect_base.hh>
#include <effects/shaded_solids/solid_fills.hh>
#include <effects/shaded_solids/solids.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A program of the card, and what it showed after three of its frames: FNV-1a over the red,
/// green and blue of its pixels, row by row.
struct solid_frames {
    std::string_view program;
    std::unique_ptr <demoscene::effect_base> (*make)();
    std::array <std::uint32_t, 3> frames;
};

/// Bas's programs of the card, and what each showed after its frames 1, 71 and 141, built with his
/// units and run in DOSBox.
const std::array <solid_frames, 5> solids{{
    {"3DCUBE", demoscene::make_polygoned_cube, {0x2df3a68d, 0xad2be49e, 0x537eab3b}},
    {"3DCUBESH", demoscene::make_shaded_cube, {0xbf282a4d, 0x7541d1c5, 0xff82f0fe}},
    {"3DHEXASH", demoscene::make_shaded_hexagon, {0x182d1712, 0xfb9eaecf, 0xe94569d3}},
    {"3DHOLESH", demoscene::make_holed_hexagon, {0xf28030c6, 0x769f1038, 0x9377d9c8}},
    {"3DL4A", demoscene::make_polygoned_l4a, {0x9117393d, 0xa422e550, 0x2fa69015}},
}};

/// 3D_TMAP1 on RETRO's Gouraud fill in place of u_vga's, and what it shows after its frames 1, 71
/// and 141: its corners as its program turned and projected them in DOSBox, filled by the
/// library's own RETRO_DrawGouraudPolygon.
const solid_frames gouraud_tmap1{"3D_TMAP1", demoscene::make_gouraud_shaded_cube,
                                 {0x1fc61805, 0x8aa64449, 0xb1084171}};

/// Johan Gardhage's programs of the card, and what each showed after its frames 1, 61 and 121,
/// built from his source and run from seed 1, its frames cleared as his library clears them.
const std::array <solid_frames, 5> retro_solids{{
    {"hiddenlinecube", demoscene::make_hiddenlinecube, {0xd2e487c9, 0x704ec006, 0xb2e5c904}},
    {"flatcube", demoscene::make_flatcube, {0x610004b6, 0x51a37ca7, 0x60195d90}},
    {"flatshadedcube", demoscene::make_flatshadedcube, {0x3d1aa610, 0x9e15c0ca, 0x5f07e045}},
    {"gouraudcube", demoscene::make_gouraudcube, {0xb4681adb, 0x0c8a3e06, 0xfb352229}},
    {"phongcube", demoscene::make_phongcube, {0xd4605789, 0x36fbbee1, 0xc4897e9d}},
}};

/// Checks that @p effect shows @p frames on its screen of @p size: its frames 1, @p rate + 1 and
/// 2·@p rate + 1, a frame a retrace at @p rate retraces a second.
void check_each_second(launcher_run& run, demoscene::effect_base& effect, int rate, neutrino::dim size,
                       const std::array <std::uint32_t, 3>& frames) {
    step(effect, 1.5f / static_cast <float>(rate));     // one retrace, and half the next
    CHECK(fnv1a(drawn(run, effect, size)) == frames[0]);
    for (std::size_t second = 1; second <= 2; ++second) {
        tick_second(effect);
        CHECK(fnv1a(drawn(run, effect, size)) == frames[second]);
    }
}

/// Checks that @p solid's port shows its frames 1, @p rate + 1 and 2·@p rate + 1 on its screen of
/// @p size, a frame a retrace at @p rate retraces a second.
void check_solid(launcher_run& run, const solid_frames& solid, int rate, neutrino::dim size) {
    CAPTURE(solid.program);
    const std::unique_ptr <demoscene::effect_base> effect = solid.make();
    check_each_second(run, *effect, rate, size, solid.frames);
}

/// 3D_13H built with each of its objects, in the order M goes through them, and what each
/// showed after its frames 1, 71 and 141.
struct object_frames {
    std::string_view object;
    std::array <std::uint32_t, 3> frames;
};

const std::array <object_frames, 9> objects_13h{{
    {"deca", {0x82cb915f, 0x5c34db5a, 0x3c9bdc8f}},
    {"cube", {0x2619b26d, 0x9f7bb998, 0x2f0ae4a5}},
    {"l4a", {0x2f89294d, 0x1f313add, 0x4feb773e}},
    {"loes", {0x58a7a2a5, 0x805f1bc3, 0x18318a38}},
    {"bar", {0xf05c2413, 0x17b7cfe1, 0x2d91c42f}},
    {"tri", {0x1dc8bd3f, 0x804e892f, 0x69f14c46}},
    {"bas", {0x78a68117, 0x44686ca1, 0x72d2b38a}},
    {"check", {0x47088919, 0x2b5f72bc, 0x65ef8740}},
    {"sven", {0x12cb103c, 0x3c6dfa77, 0x549d3f8b}},
}};

/// 3D_LINE built with each of its objects, in the order M goes through them, and what each showed
/// after its frames 1, 71 and 141, read from the VGA's memory.
const std::array <object_frames, 2> objects_line{{
    {"cube", {0x31a5c465, 0x2b1c5315, 0x309db531}},
    {"deca", {0xe8f863b5, 0x88c13cb9, 0xaeced635}},
}};

/// Checks that @p make's program draws each of @p objects as the program built with it drew it,
/// pressing M before the first frame as often as the object's place.
void check_built_objects(launcher_run& run, std::unique_ptr <demoscene::effect_base> (*make)(),
                         std::span <const object_frames> objects) {
    for (std::size_t k = 0; k < objects.size(); ++k) {
        CAPTURE(objects[k].object);
        const std::unique_ptr <demoscene::effect_base> effect = make();
        for (std::size_t i = 0; i < k; ++i) {
            step(*effect, 0.0f, neutrino::key::m);
        }
        check_each_second(run, *effect, 70, {320, 200}, objects[k].frames);
    }
}

/// What 3D_13H built with deca showed after its frame 211.
constexpr std::uint32_t deca_frame_211 = 0x0e180e80;

/// What 3DL4A showed after its frame 32, where the L seen edge-on reaches across the screen.
constexpr std::uint32_t l4a_frame_32 = 0x0bbe9348;

/// What 3DHEXASH showed after its frame 27, where its sixth face, which it does not draw, would
/// show past the five it does.
constexpr std::uint32_t hexash_frame_27 = 0x7325690b;

/// The columns of row @p y holding colour @p c, first and last, or -1 and -1 for none; they must
/// run unbroken.
std::pair <int, int> run_of(const std::vector <std::uint8_t>& screen, int y, std::uint8_t c) {
    const std::vector <int> xs = columns_in(screen, 320, y, c);
    const int first = xs.empty() ? -1 : xs.front();
    const int last = xs.empty() ? -1 : xs.back();
    CHECK(static_cast <int>(xs.size()) == (xs.empty() ? 0 : last - first + 1));
    return {first, last};
}

} // namespace

TEST_SUITE("demoscene::effects::shaded_solids") {
    TEST_CASE("Space cycles Bas's solids, then Gardhage's, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(49, {"3DCUBE:", "3DCUBESH:", "3DHEXASH:", "3DHOLESH:", "3DL4A:",
                                               "3D_13H, deca:", "3D_LINE, cube:", "3D_TMAP1:", "hiddenlinecube.cpp:",
                                               "flatcube.cpp:", "flatshadedcube.cpp:", "gouraudcube.cpp:",
                                               "phongcube.cpp:"}) == 13);
    }

    TEST_CASE("each of Bas's solids draws what its program drew, a frame a retrace") {
        launcher_run run({});                   // the renderer needs the application
        for (const solid_frames& solid : solids) {
            check_solid(run, solid, 70, {320, 200});
        }
    }

    TEST_CASE("3D_TMAP1 draws its program's cube with RETRO's Gouraud fill, a frame a retrace") {
        launcher_run run({});
        check_solid(run, gouraud_tmap1, 70, {320, 200});
    }

    TEST_CASE("each of Gardhage's solids draws what his program drew, a frame a retrace of 60 Hz") {
        launcher_run run({});
        for (const solid_frames& solid : retro_solids) {
            check_solid(run, solid, 60, {320, 240});
        }
    }

    TEST_CASE("3D_13H draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_polygoned_objects, objects_13h);
    }

    TEST_CASE("3D_LINE draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_hidden_lines, objects_line);
    }

    TEST_CASE("3D_13H's next object goes on with the angles, and the last object's next is the first") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_polygoned_objects();
        step(*effect, 1.5f / 70.0f);
        tick_second(*effect);
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects_13h[0].frames[1]);
        step(*effect, 0.0f, neutrino::key::m);
        tick_second(*effect);
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects_13h[1].frames[2]);   // cube, frame 141
        for (std::size_t i = 1; i < objects_13h.size(); ++i) {
            step(*effect, 0.0f, neutrino::key::m);
        }
        tick_second(*effect);
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == deca_frame_211);
    }

    TEST_CASE("3DL4A fills a letter seen edge-on, its corners on one row, to the end the polygon before left") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_polygoned_l4a();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 31; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == l4a_frame_32);
    }

    TEST_CASE("3DHEXASH draws its five nearest faces only") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_shaded_hexagon();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 26; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == hexash_frame_27);
    }

    TEST_CASE("clipped_polygon fills each row from its smaller end to its larger, clipped to the screen") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::clipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{10, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        CHECK(std::ranges::count(screen, 1) == 11 * 41);

        std::vector <std::uint8_t> covered(64000, 0);
        demoscene::clipped_polygon{}.fill(covered, {-30, 400, 400, -30}, {-5, -5, 250, 250}, 2);
        CHECK(std::ranges::count(covered, 2) == 64000);

        std::vector <std::uint8_t> off(64000, 0);
        demoscene::clipped_polygon{}.fill(off, {10, 50, 50, 10}, {200, 200, 210, 210}, 3);
        demoscene::clipped_polygon{}.fill(off, {10, 50, 50, 10}, {-20, -20, -1, -1}, 3);
        CHECK(std::ranges::count(off, 3) == 0);
    }

    TEST_CASE("clipped_polygon keeps its row ends between fills, as the programs' stack does") {
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::clipped_polygon{}.fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(fresh, 15, 2) == std::pair{0, 20});        // the other end from the table of 0s

        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::clipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(screen, 15, 2) == std::pair{20, 50});      // the other end the square left
        CHECK(std::ranges::count(screen, 2) == 31);
    }

    TEST_CASE("unclipped_polygon fills from one pixel left of a row's smaller end, not where an end is 0") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::unclipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{9, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        polygon.fill(screen, {0, 40, 40, 0}, {30, 30, 40, 40}, 2);
        CHECK(std::ranges::count(screen, 2) == 0);

        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(run_of(screen, 15, 3) == std::pair{19, 50});      // the other end the square left
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::unclipped_polygon{}.fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(std::ranges::count(fresh, 3) == 0);               // the other end 0, from the table

        std::vector <std::uint8_t> edges(64000, 0);
        demoscene::unclipped_polygon{}.fill(edges, {1, 319, 319, 1}, {0, 0, 199, 199}, 4);
        CHECK(std::ranges::count(edges, 4) == 64000);
    }

    TEST_CASE("unclipped_polygon throws for a corner off the screen, drawing nothing") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::unclipped_polygon polygon;
        CHECK_THROWS_AS(polygon.fill(screen, {-1, 50, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 320, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, -1, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 200}, 1), std::out_of_range);
        CHECK(std::ranges::count(screen, 0) == 64000);
    }
}
