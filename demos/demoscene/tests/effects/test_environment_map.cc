//
// Card 27, Environment-Mapped 3D Objects: the programs Space cycles, TEX, TEX3, 3D/TEX and the
// gallery's own chrome polyhedra, and the ports' frames against their programs', for each object
// O takes and each answer their keys change.
//
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// O pressed @p times, every other frame from frame @p from: the object that many on from Boingtor.
std::vector <frame_key> objects_on(int times, int from = 0) {
    std::vector <frame_key> keys;
    for (int k = 0; k < times; ++k) {
        keys.push_back({from + 2 * k, neutrino::key::o});
    }
    return keys;
}

/// @p first's keys, then @p then's.
std::vector <frame_key> joined(std::vector <frame_key> first, const std::vector <frame_key>& then) {
    first.insert(first.end(), then.begin(), then.end());
    return first;
}

} // namespace

TEST_SUITE("demoscene::effects::environment_map") {
    TEST_CASE("Space cycles TEX, TEX3, 3D/TEX and the gallery's chrome polyhedra, each with its formula") {
        launcher_run run({});
        CHECK(check_variants(27, {"TEX:", "TEX3:", "3D/TEX:", "The gallery's own chrome polyhedra:"})
              == variants_shown{.formulas = 4, .files = 4});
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

    // Compared with reference runs of TEX3 built from its source with the TEX directory's OBJs,
    // answered at its start, the port matched every pass of each, frame n showing pass n + 1:
    // Boingtor's 586, the cube's, CUBOID's, TOR4's, VDOPC's, X's and Y's 516 and FACE's 541,
    // Boingtor's 516 answered Y to Double, to Two Colours and to both, FACE's 563 and X's 516 to
    // both, each a whole cycle of 512 passes, the wobble's too. The program as shipped gave the
    // same passes for Boingtor
    TEST_CASE("TEX3 wobbles Boingtor's points and normals by the pass, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{0, 0x634f390d}, {1, 0x5a5744cf}, {2, 0x2e0e273c}, {7, 0xe56b25ac}, {8, 0x2012d72a},
                      {63, 0xb1fd6d75}, {64, 0x3cd04b81}, {127, 0x34eea839}, {200, 0x8ecc5f22}, {255, 0x2583d2bb},
                      {256, 0xdac37a78}, {383, 0xacb76b11}, {450, 0x022c70b2}, {510, 0x13c3ae8d}, {511, 0x0306256f},
                      {512, 0x634f390d}, {513, 0x5a5744cf}, {585, 0xa9fa6b70}});
    }

    TEST_CASE("O takes TEX3's objects in turn, each wobbling from its start, as its program's answers did") {
        launcher_run run({});
        {
            CAPTURE("the cube");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(1),
                         {{0, 0x437637f2}, {1, 0x83fbeeb2}, {128, 0x09f567de}, {255, 0x66c707f5}, {384, 0xbc67e06e},
                          {511, 0xa0062339}, {515, 0x8a79b248}});
        }
        {
            CAPTURE("CUBOID");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(2),
                         {{2, 0xe2a9d53a}, {3, 0xcff99e4b}, {130, 0x330808c4}, {257, 0x2c1b0976}, {386, 0x4d87da6a},
                          {513, 0xdd789642}, {517, 0x302488cd}});
        }
        {
            CAPTURE("FACE");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(3),
                         {{4, 0x9e435d37}, {5, 0x4550f3fe}, {132, 0x640fb9f9}, {259, 0x962bfb3f}, {388, 0x08effde5},
                          {515, 0xed129697}, {519, 0x13a577a5}});
        }
        {
            CAPTURE("TOR4");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(4),
                         {{6, 0x2ee9f589}, {7, 0x5e863f7a}, {134, 0x57f42fe5}, {261, 0xd4cc319d}, {390, 0xbe04dd52},
                          {517, 0xc44cd5d8}, {521, 0xba7971fd}});
        }
        {
            CAPTURE("VDOPC");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(5),
                         {{8, 0x05690d8a}, {9, 0x1f549be1}, {136, 0xdfdc160d}, {263, 0x96c187e0}, {392, 0x51ae97e1},
                          {519, 0x377b519e}, {523, 0x155be8ef}});
        }
        {
            CAPTURE("X");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(6),
                         {{10, 0x0a33a976}, {11, 0xab662c38}, {138, 0x2c38ccae}, {265, 0x7b7cf508}, {394, 0x297304ba},
                          {521, 0x2d5ad867}, {525, 0x44090564}});
        }
        {
            CAPTURE("Y");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, objects_on(7),
                         {{12, 0x6b1887c9}, {13, 0x2e174e75}, {140, 0x9bd805d2}, {267, 0x59b29781}, {396, 0x7f5898ac},
                          {523, 0x806d3c4c}, {527, 0x8f8e0172}});
        }
    }

    TEST_CASE("D draws TEX3's object again each pass, turned by -2a, a and 2a, as its Double answer did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
        check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::d}},
                     {{0, 0x5d04682a}, {1, 0x558c3d62}, {2, 0xe2a81026}, {7, 0xf3ed41da}, {8, 0x0b0d79e7},
                      {63, 0x96b75e66}, {64, 0x25d68887}, {127, 0x5f2f504b}, {200, 0x942b2ddf}, {255, 0x2583d2bb},
                      {256, 0x0d21af88}, {383, 0xbcc45be7}, {450, 0x2a6664b1}, {510, 0xc4d787c8}, {511, 0x0306256f},
                      {512, 0x5d04682a}, {513, 0x558c3d62}});
    }

    TEST_CASE("T gives TEX3's first, third and every other face the second colours, as its Two Colours answer did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
        check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::t}},
                     {{0, 0xb8c632d6}, {1, 0x4220c10e}, {2, 0x5a9332f1}, {7, 0x0aa96cde}, {8, 0x08fa15e0},
                      {63, 0xed9f60cd}, {64, 0xed0b7483}, {127, 0x787005c3}, {200, 0x9660d9b2}, {255, 0x8f4c41af},
                      {256, 0x5bd40f61}, {383, 0xb09d9f75}, {450, 0x8e4613ec}, {510, 0xa25fbb5c}, {511, 0x930d1c80},
                      {512, 0xb8c632d6}, {513, 0x4220c10e}});
    }

    TEST_CASE("D and T together, for Boingtor, FACE and X, as both answers did") {
        launcher_run run({});
        {
            CAPTURE("Boingtor");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::d}, {2, neutrino::key::t}},
                         {{2, 0x444c8706}, {3, 0x140e9618}, {130, 0x9463b278}, {257, 0x8f4c41af}, {386, 0xab8d4785},
                          {513, 0x930d1c80}, {517, 0x41e91660}});
        }
        {
            CAPTURE("FACE");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200},
                         joined(objects_on(3), {{6, neutrino::key::d}, {8, neutrino::key::t}}),
                         {{8, 0x14416ce4}, {9, 0x96bcf159}, {136, 0x80a517bf}, {263, 0xb2e38938}, {392, 0xfa492208},
                          {519, 0x77b20987}, {523, 0xb0eb6c06}});
        }
        {
            CAPTURE("X, its answers kept as O takes it");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
            check_frames(run, *effect, 70, {320, 200},
                         joined({{0, neutrino::key::d}, {2, neutrino::key::t}}, objects_on(6, 4)),
                         {{14, 0xab4ebf78}, {15, 0xd9eaee33}, {142, 0xe8486cf1}, {269, 0x10948ba0}, {398, 0xe4d3ef44},
                          {525, 0x2644768b}, {529, 0x454f7699}});
        }
    }

    TEST_CASE("D and T start TEX3 again with their answers, and pressed again take them back") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 1);
        check_frames(run, *effect, 70, {320, 200},
                     {{100, neutrino::key::d}, {200, neutrino::key::d}, {300, neutrino::key::t}},
                     {{99, 0x7aa6268c}, {100, 0x5d04682a}, {101, 0x558c3d62}, {199, 0x2e76afdc}, {200, 0x634f390d},
                      {201, 0x5a5744cf}, {300, 0xb8c632d6}, {350, 0x550daaf0}});
    }

    // Compared with reference runs of 3D/TEX built from its source with its directory's OBJs,
    // answered at its start, the port matched every pass of each: Boingtor's 586, the cube's,
    // CUBOID's, TOR4's, VDOPC's, X's and Y's 516 and FACE's 513, and answered Y to Wobble,
    // Boingtor's and X's 516 and FACE's 543. Answered Y to Double, it gave Boingtor's 516 passes as
    // N did, and as shipped the same passes for Boingtor
    TEST_CASE("3D/TEX shows Boingtor for red and blue glasses, each view on every other column, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{0, 0x19a1471b}, {1, 0x0d47ccfe}, {2, 0x7a229c6d}, {7, 0xeb5b55b3}, {8, 0x7a6533fe},
                      {63, 0x6b9898ee}, {64, 0x5bfa8497}, {127, 0xf00b958c}, {200, 0x87f41358}, {255, 0xb5c4eac6},
                      {256, 0xf9440ce5}, {383, 0x9747ca94}, {450, 0x836a6f2a}, {510, 0x76cc0877}, {511, 0x6f06d66b},
                      {512, 0x19a1471b}, {513, 0x0d47ccfe}, {585, 0x17d8e03f}});
    }

    TEST_CASE("O takes 3D/TEX's objects in turn, as its program's answers did") {
        launcher_run run({});
        {
            CAPTURE("the cube");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(1),
                         {{0, 0xd9714f51}, {1, 0x0ffb2cb7}, {128, 0xc17e00ee}, {255, 0xcdf4ca04}, {384, 0x93f7eecd},
                          {511, 0xe8604ce1}, {515, 0x4a9ec6cc}});
        }
        {
            CAPTURE("CUBOID");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(2),
                         {{2, 0x59e93fc1}, {3, 0x6091352e}, {130, 0xe7c068ef}, {257, 0xcbe83968}, {386, 0xbed92a10},
                          {513, 0x44e720ce}, {517, 0x52261e0b}});
        }
        {
            CAPTURE("FACE");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(3),
                         {{4, 0xf6178267}, {5, 0x74272608}, {132, 0x4d1d0895}, {259, 0x9a547c0e}, {388, 0x31925b10},
                          {515, 0x4422223d}});
        }
        {
            CAPTURE("TOR4");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(4),
                         {{6, 0xbae20fd8}, {7, 0x82048e00}, {134, 0x1dea35d3}, {261, 0xac8493f6}, {390, 0xc6d0a106},
                          {517, 0xea2fbd29}, {521, 0x361970b2}});
        }
        {
            CAPTURE("VDOPC");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(5),
                         {{8, 0x3d9c0e9a}, {9, 0xe58d086f}, {136, 0xe1afcece}, {263, 0xacf65fca}, {392, 0x32654796},
                          {519, 0x94ef88f5}, {523, 0xfd22e273}});
        }
        {
            CAPTURE("X");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(6),
                         {{10, 0x7daee6d2}, {11, 0xd5b9d68a}, {138, 0x42240f3d}, {265, 0x881022a9}, {394, 0xca60da6a},
                          {521, 0x2ff10497}, {525, 0x2f121376}});
        }
        {
            CAPTURE("Y");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, objects_on(7),
                         {{12, 0x6b3d8741}, {13, 0x01fe0873}, {140, 0xb6e1cd30}, {267, 0xa8e26207}, {396, 0x19bd5881},
                          {523, 0xa32b2c20}, {527, 0x1c18b052}});
        }
    }

    TEST_CASE("W wobbles 3D/TEX's object, for Boingtor, FACE and X, as its Wobble answer did") {
        launcher_run run({});
        {
            CAPTURE("Boingtor");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::w}},
                         {{0, 0x7aca4d9c}, {1, 0xd98c5131}, {2, 0x92845ab8}, {7, 0xcf953021}, {8, 0xe7e98f19},
                          {63, 0xb756bea6}, {64, 0xa43e961e}, {127, 0x306a0e8a}, {200, 0xc4bfb256}, {255, 0xbccde9bb},
                          {256, 0x84c2c150}, {383, 0x4f2bcb7a}, {450, 0x82f550da}, {510, 0x949c29cd}, {511, 0x2bcaa6fe},
                          {512, 0x7aca4d9c}, {513, 0xd98c5131}});
        }
        {
            CAPTURE("FACE");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, joined(objects_on(3), {{6, neutrino::key::w}}),
                         {{6, 0x63323602}, {7, 0x7bcf05a5}, {134, 0xe58e9b01}, {261, 0x86d957fe}, {390, 0xa0d95140},
                          {517, 0x898adf32}, {521, 0xd6ddbe2c}});
        }
        {
            CAPTURE("X, its answer kept as O takes it");
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
            check_frames(run, *effect, 70, {320, 200}, joined({{0, neutrino::key::w}}, objects_on(6, 2)),
                         {{12, 0x9625f9ce}, {13, 0xff633b51}, {140, 0x1d1ee622}, {267, 0x3df9c4ef}, {396, 0x6566f79a},
                          {523, 0x2013dbbc}, {527, 0xc796f971}});
        }
    }

    TEST_CASE("W starts 3D/TEX again with its answer, and pressed again takes it back") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(27, 2);
        check_frames(run, *effect, 70, {320, 200}, {{100, neutrino::key::w}, {200, neutrino::key::w}},
                     {{99, 0xee43dc36}, {100, 0x7aca4d9c}, {101, 0xd98c5131}, {199, 0xf0a3c97a}, {200, 0x19a1471b},
                      {201, 0x0d47ccfe}});
    }
}
