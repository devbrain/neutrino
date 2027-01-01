//
// Card 49, Shaded Solids: the programs Space cycles, Bas's and Gardhage's solids' frames against
// their programs', and 3D_13H's and 3D_LINE's objects.
//
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include <gallery/effect_base.hh>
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
    {"3DCUBE", demoscene::make_filled_cube, {0x2df3a68d, 0xad2be49e, 0x537eab3b}},
    {"3DCUBESH", demoscene::make_depth_shaded_cube, {0xbf282a4d, 0x7541d1c5, 0xff82f0fe}},
    {"3DHEXASH", demoscene::make_depth_shaded_hexagon, {0x182d1712, 0xfb9eaecf, 0xe94569d3}},
    {"3DHOLESH", demoscene::make_holed_hexagon, {0xf28030c6, 0x769f1038, 0x9377d9c8}},
    {"3DL4A", demoscene::make_filled_letters, {0x9117393d, 0xa422e550, 0x2fa69015}},
}};

/// 3D_TMAP1 on RETRO's Gouraud fill in place of u_vga's, and what it shows after its frames 1, 71
/// and 141: its corners as its program turned and projected them in DOSBox, filled by the
/// library's own RETRO_DrawGouraudPolygon.
const solid_frames gouraud_tmap1{"3D_TMAP1", demoscene::make_depth_gouraud_cube,
                                 {0x1fc61805, 0x8aa64449, 0xb1084171}};

/// Johan Gardhage's programs of the card, and what each showed after its frames 1, 61 and 121,
/// built from his source and run from seed 1, its frames cleared as his library clears them.
const std::array <solid_frames, 5> cube_frames{{
    {"hiddenlinecube", demoscene::make_hidden_line_cube, {0xd2e487c9, 0x704ec006, 0xb2e5c904}},
    {"flatcube", demoscene::make_flat_colored_cube, {0x610004b6, 0x51a37ca7, 0x60195d90}},
    {"flatshadedcube", demoscene::make_flat_shaded_cube, {0x3d1aa610, 0x9e15c0ca, 0x5f07e045}},
    {"gouraudcube", demoscene::make_gouraud_shaded_cube, {0xb4681adb, 0x0c8a3e06, 0xfb352229}},
    {"phongcube", demoscene::make_phong_shaded_cube, {0xd4605789, 0x36fbbee1, 0xc4897e9d}},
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

/// The keys pressed on @p count frames in a row from @p first, one a frame.
std::vector <frame_key> presses(neutrino::key k, int first, int count = 1) {
    std::vector <frame_key> keys;
    for (int i = 0; i < count; ++i) {
        keys.push_back({first + i, k});
    }
    return keys;
}

/// A reference run of DEMO1, built from X-Sharp's sources with Open Watcom C and run in an
/// emulated PC, answered Return at its start: the keys pressed, at the frames the test presses
/// them at, and what it showed after some of its frames, its blank first page frame 0.
struct demo1_run {
    std::string_view name;
    std::vector <std::vector <frame_key>> keys;
    std::vector <frame_hash> frames;
};

std::vector <demo1_run> demo1_runs() {
    using neutrino::key;
    return {
        // free, 7200 passes, the turn drifting in its rounded products
        {"free",
         {},
         {
             {0, 0x85476dc5}, {1, 0xc93f0717}, {2, 0xd03775df}, {3, 0xaf597484}, {4, 0x8e4571af}, {90, 0xbd278f2f},
             {360, 0xc93f0717}, {361, 0xc93f0717}, {1800, 0xc93f0717}, {3600, 0xc93f0717}, {7199, 0x76a8c3a6}
         }},
        // spots 0 and 1 switched on before the first pass's keys are read: they light the second
        {"early",
         {
             presses(key::num_0, 1), presses(key::num_1, 2)
         },
         {
             {1, 0xc93f0717}, {2, 0xe265f8df}, {7, 0xa5dc372b}
         }},
        // the spots and the ambient light switched one at a time: 0, 1, 2, B, 0, 1, B, 2
        {"lights",
         {
             presses(key::num_0, 100), presses(key::num_1, 200), presses(key::num_2, 300), presses(key::b, 400),
             presses(key::num_0, 500), presses(key::num_1, 600), presses(key::b, 700), presses(key::num_2, 800)
         },
         {
             {100, 0x3d219f4f}, {101, 0xa208a1d4}, {200, 0x7c600b8b}, {300, 0x896d6d94}, {400, 0x187cdb5e},
             {500, 0x4e1618ae}, {600, 0x54aed74e}, {700, 0xbc9fa383}, {800, 0x115fbfda}, {899, 0xb9c7faf2}
         }},
        // S eight times, twice on passes in a row: the spin about z, x, y and round again
        {"spin",
         {
             presses(key::s, 60), presses(key::s, 200), presses(key::s, 340), presses(key::s, 480),
             presses(key::s, 620), presses(key::s, 760, 2), presses(key::s, 900)
         },
         {
             {60, 0x7830a881}, {61, 0xd15b8c2a}, {200, 0x5853866d}, {340, 0xcd2e0b9a}, {480, 0x4cb04428},
             {620, 0x123127a2}, {760, 0x51444e1f}, {761, 0x1d31b40c}, {900, 0xbc22bab8}, {1099, 0xdefeafcd}
         }},
        // spot 0 on, then 40 lefts, 30 ups, 80 rights, 60 downs and a left
        {"moves",
         {
             presses(key::num_0, 50), presses(key::left, 100, 40), presses(key::up, 140, 30),
             presses(key::right, 170, 80), presses(key::down, 250, 60), presses(key::left, 320)
         },
         {
             {50, 0x38830f4a}, {139, 0x495caad3}, {169, 0x5c20ed79}, {249, 0x08d15e7e}, {309, 0x97e41811},
             {320, 0x49f1653d}, {329, 0x8bbf3dce}
         }},
        // all three spots on, the ball toward the viewer to the nearest, then off each of the
        // screen's sides, away 3 and toward 5
        {"near",
         {
             presses(key::num_0, 20), presses(key::num_1, 21), presses(key::num_2, 22), presses(key::t, 50, 12),
             presses(key::left, 100, 80), presses(key::right, 180, 160), presses(key::left, 340, 80),
             presses(key::up, 420, 80), presses(key::down, 500, 160), presses(key::up, 660, 40),
             presses(key::a, 750, 3), presses(key::t, 800, 5)
         },
         {
             {22, 0xfadfbc7e}, {61, 0xe2813338}, {62, 0xbd0503f7}, {130, 0x8723a257}, {166, 0x6f3c0884},
             {200, 0xdfbbf218}, {260, 0x9a9c6ca7}, {300, 0xa53ec281}, {380, 0x67274ce3}, {450, 0xe790ad25},
             {475, 0x1249ef45}, {560, 0x45f6df99}, {620, 0x6189bb06}, {700, 0x42c0d124}, {752, 0xf8f0db2c},
             {804, 0x9c3d3acc}, {899, 0xff493a3e}
         }},
        // the spots, the ambient light, the spin and the moves mixed
        {"mix",
         {
             presses(key::num_0, 30), presses(key::s, 40), presses(key::left, 50, 20), presses(key::num_2, 80),
             presses(key::t, 90, 8), presses(key::s, 100), presses(key::b, 110), presses(key::up, 120, 15),
             presses(key::s, 140), presses(key::num_1, 150), presses(key::right, 160, 50), presses(key::a, 220, 4),
             presses(key::s, 230), presses(key::down, 240, 30), presses(key::num_0, 280), presses(key::s, 290),
             presses(key::b, 300)
         },
         {
             {40, 0x11f47909}, {70, 0x4d551ceb}, {98, 0x5c5028d6}, {110, 0xf3d87b10}, {135, 0xedef8f7f},
             {151, 0xb1e686e0}, {210, 0xdd42ac27}, {224, 0xe8444285}, {231, 0x6c18067e}, {270, 0x8c8d9e15},
             {300, 0xbf92a2aa}, {799, 0xed1812f5}
         }},
        // spot 1 on, then away on 673 passes in a row
        {"far",
         {
             presses(key::num_1, 10), presses(key::a, 50, 673)
         },
         {
             {10, 0x702213c2}, {300, 0x53501040}, {600, 0x7cd65085}, {704, 0xa80c88b0}, {710, 0x2b6b6fae},
             {722, 0x3fb627b0}
         }},
    };
}

} // namespace

TEST_SUITE("demoscene::effects::shaded_solids") {
    TEST_CASE("Space cycles Bas's solids, then Gardhage's, then DEMO1, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(49, {"3DCUBE:", "3DCUBESH:", "3DHEXASH:", "3DHOLESH:", "3DL4A:",
                                               "3D_13H, deca:", "3D_LINE, cube:", "3D_TMAP1:", "hiddenlinecube.cpp:",
                                               "flatcube.cpp:", "flatshadedcube.cpp:", "gouraudcube.cpp:",
                                               "phongcube.cpp:", "DEMO1:"})
              == variants_shown{.formulas = 14, .files = 14});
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
        for (const solid_frames& solid : cube_frames) {
            check_solid(run, solid, 60, {320, 240});
        }
    }

    TEST_CASE("3D_13H draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_depth_shaded_objects, objects_13h);
    }

    TEST_CASE("3D_LINE draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_hidden_lines, objects_line);
    }

    TEST_CASE("3D_13H's next object goes on with the angles, and the last object's next is the first") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_depth_shaded_objects();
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
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_filled_letters();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 31; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == l4a_frame_32);
    }

    TEST_CASE("3DHEXASH draws its five nearest faces only") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_depth_shaded_hexagon();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 26; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == hexash_frame_27);
    }

    TEST_CASE("DEMO1 draws what its program drew, a pass a retrace of 60 Hz, the keys read after each pass") {
        launcher_run run({});
        for (const demo1_run& r : demo1_runs()) {
            CAPTURE(r.name);
            std::vector <frame_key> keys;
            for (const std::vector <frame_key>& k : r.keys) {
                keys.insert(keys.end(), k.begin(), k.end());
            }
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_spotlit_ball();
            check_frames(run, *effect, 60, {320, 240}, keys, r.frames);
        }
    }
}
