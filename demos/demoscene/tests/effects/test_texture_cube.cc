//
// Card 42, 3D Texture-Mapped Cube: the programs Space cycles, and the cubes' frames against their
// programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::texture_cube") {
    TEST_CASE("Space cycles the gallery's own, plasmacube.cpp, scrollercube.cpp and 3D_TMAP3, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(42, {"The gallery's own:", "plasmacube.cpp:", "scrollercube.cpp:", "3D_TMAP3:"})
              == variants_shown{.formulas = 4, .files = 4});
    }

    // 3D_TMAP3's hashes are the port's own, whose frames were checked against the program's
    // polygon calls.
    TEST_CASE("plasmacube.cpp, scrollercube.cpp and 3D_TMAP3 draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 1);  // plasmacube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x159831e5}, {300, 0xcb45e651}, {599, 0x83cc55f5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 2);  // scrollercube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xa6a75c1f}, {300, 0x57c2554f}, {599, 0x60e6c7bf}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 3);  // 3D_TMAP3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x26170fe0}, {55, 0x315aca24}, {109, 0xd5225621}});
        }
    }
}
