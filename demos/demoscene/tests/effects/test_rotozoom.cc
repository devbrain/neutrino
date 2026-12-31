//
// Card 25, Texture Rotozoomer: the programs Space cycles, and TEXTURE's frames against its
// program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::rotozoom") {
    TEST_CASE("Space cycles TEXTURE and the gallery's own, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(25, {"TEXTURE:", "The gallery's own:"}) == 2);
    }

    TEST_CASE("TEXTURE draws what its program drew, and starts again on Enter") {
        // Its frames repeat after 720; the reference run's matched all of them and 72 more
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(25, 0);
        check_frames(run, *effect, 70, {320, 200}, {{700, neutrino::key::return_key}},
                     {{45, 0x43d9d3ad}, {100, 0x8ac8e404}, {360, 0x29f6c9a9}, {450, 0x55f882e0}, {600, 0x19bd3a9b},
                      {800, 0x8ac8e404}});
    }
}
