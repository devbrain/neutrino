//
// Card 26, Textured 3D Cylinder Tunnel: the programs Space cycles, the gallery's plasma tunnel
// among them, and wormhole's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::tunnel") {
    TEST_CASE("Space cycles the cylinder tunnel, wormhole and the plasma tunnel, each with its formula and text") {
        launcher_run run({});
        CHECK(check_variants(26, {"The gallery's own cylinder tunnel:", "wormhole:",
                                  "The gallery's own plasma tunnel:"}) == variants_shown{.formulas = 3, .files = 3});
    }

    TEST_CASE("wormhole draws what its program drew; M changes its") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(26, 1);  // wormhole
            check_frames(run, *effect, 70, {320, 200}, {{1000, neutrino::key::m}, {1100, neutrino::key::m}},
                         {{500, 0x55ca7ee3}, {1050, 0xf0082109}, {1599, 0x84623b4d}});
        }
    }
}
