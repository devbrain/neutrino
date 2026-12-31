//
// Card 27, Environment-Mapped 3D Objects: the programs Space cycles, TEX and the gallery's own
// chrome polyhedra, and TEX's frames against its program's, for each object O takes.
//
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// O pressed @p times, every other frame from frame 0: the object that many on from Boingtor.
std::vector <frame_key> objects_on(int times) {
    std::vector <frame_key> keys;
    for (int k = 0; k < times; ++k) {
        keys.push_back({2 * k, neutrino::key::o});
    }
    return keys;
}

} // namespace

TEST_SUITE("demoscene::effects::environment_map") {
    TEST_CASE("Space cycles TEX and the gallery's chrome polyhedra, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(27, {"TEX:", "The gallery's own chrome polyhedra:"}) == 2);
    }

    // Compared with reference runs of the program built from its source, answered Return, N and N
    // for Boingtor, and the object's name, Return, N and N for the others, the port matched every
    // pass of each, frame n showing pass n + 1 of its object: Boingtor's 593, the cube's,
    // CUBOID's, TOR4's, VDOPC's, X's and Y's 523 and FACE's 1182, the angle coming round to 0 at
    // pass 512, faces reaching above and below the screen for FACE, X and Y. The program as
    // shipped gave the same passes for Boingtor
    TEST_CASE("TEX turns Boingtor, texture- and environment-mapped, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{0, 0xb1f49b1b}, {1, 0xdb486500}, {2, 0xce26e0af}, {63, 0x48a8b18c}, {127, 0x6cb0cbd2},
                      {200, 0x16eadfa0}, {255, 0x875adf54}, {256, 0x9eb68930}, {383, 0x27437bda}, {450, 0xde045786},
                      {510, 0xe4f43ba4}, {511, 0x5d62980c}, {512, 0xb1f49b1b}, {592, 0x097e2ed2}});
    }

    TEST_CASE("O starts TEX again with the cube, its C answer") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
        check_frames(run, *effect, 70, {320, 200}, {{100, neutrino::key::o}},
                     {{100, 0x16b9f5b3}, {101, 0xf7c3738d}, {102, 0x8f282892}, {164, 0x505a528a}, {228, 0xc4f62699},
                      {355, 0xf9490cbe}, {400, 0x210f6f6c}, {500, 0xde6cb8fc}, {611, 0xaa103bd4}, {612, 0x16b9f5b3},
                      {622, 0xd82b6989}});
    }

    TEST_CASE("O takes FACE, its faces reaching past the screen's top and bottom, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
        check_frames(run, *effect, 70, {320, 200}, objects_on(3),
                     {{4, 0xa99e4ae7}, {5, 0xb0255d72}, {54, 0xe6ccea2d}, {104, 0x5f122041}, {204, 0xeb465c21},
                      {260, 0x64a8d399}, {304, 0xf5f78015}, {404, 0xd94c33e6}, {515, 0xd342830d}, {604, 0x7170b161},
                      {1004, 0x21ade4ad}, {1185, 0x048581bd}});
    }

    TEST_CASE("O takes X, from row -49 to 249, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
        check_frames(run, *effect, 70, {320, 200}, objects_on(6),
                     {{10, 0xf81b8e5f}, {11, 0x1817e0a4}, {70, 0x7939113b}, {130, 0xa1a986ca}, {190, 0x32fdae32},
                      {266, 0x8d7ccc9a}, {310, 0x9f376d8a}, {370, 0xffd61a8f}, {430, 0xfd2114c8}, {521, 0x30d24ff8},
                      {532, 0x7e0bfaeb}});
    }

    TEST_CASE("O takes CUBOID, TOR4, VDOPC and Y in turn, as their program's answers did") {
        launcher_run run({});
        {
            CAPTURE("CUBOID");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
            check_frames(run, *effect, 70, {320, 200}, objects_on(2),
                         {{2, 0x2c1f010c}, {257, 0x35969f11}, {513, 0x4b91f425}});
        }
        {
            CAPTURE("TOR4");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
            check_frames(run, *effect, 70, {320, 200}, objects_on(4),
                         {{6, 0xec1c95f0}, {261, 0xc4381eef}, {517, 0x61a53294}});
        }
        {
            CAPTURE("VDOPC");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
            check_frames(run, *effect, 70, {320, 200}, objects_on(5),
                         {{8, 0xe5a0ba9b}, {263, 0xf68cb9ea}, {519, 0x5174ec31}});
        }
        {
            CAPTURE("Y");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
            check_frames(run, *effect, 70, {320, 200}, objects_on(7),
                         {{12, 0x20a5312d}, {267, 0x90b376bd}, {523, 0x06d63133}});
        }
    }

    TEST_CASE("O after Y comes back to Boingtor, from its start") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 0);
        check_frames(run, *effect, 70, {320, 200}, objects_on(8),
                     {{14, 0xb1f49b1b}, {15, 0xdb486500}, {114, 0x89275362}});
    }
}
