//
// Card 15, 3D Translucent Glass: the programs Space cycles, and TRNSVECT's frames against its
// program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::glass") {
    TEST_CASE("Space cycles TRNSVECT and the gallery's own, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(15, {"TRNSVECT:", "The gallery's own:"}) == variants_shown{.formulas = 2, .files = 2});
    }

    TEST_CASE("TRNSVECT draws what its program drew, and starts again on Enter") {
        // Its frames repeat after 360; the reference run's matched all of them and 31 more
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(15, 0);
        check_frames(run, *effect, 70, {320, 200}, {{400, neutrino::key::return_key}},
                     {{0, 0xaa837256}, {120, 0x9946bc20}, {359, 0xf4db4e09}, {400, 0xaa837256}, {520, 0x9946bc20}});
    }
}
