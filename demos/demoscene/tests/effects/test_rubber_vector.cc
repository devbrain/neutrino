//
// Card 61, Rubber Vector: RUBBER2's frames against its program's, and Enter starting it again.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::rubber_vector") {
    // Compared with a reference run of the program waiting for each retrace itself, as its timer
    // made it do, the port matched all 327 of its passes, frame n showing pass n + 1. Black until
    // the rows reach the frames that hold the cube, then the cube growing up the screen a row a
    // pass, and from pass 101 on every row from a frame drawn in this run
    TEST_CASE("RUBBER2 turns its cube, each row from a pass before, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(61);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{0, 0xff8dcdc5}, {48, 0x7539bd59}, {50, 0x9d1aec05}, {99, 0x15008dc5}, {100, 0xd1ecc959},
                      {101, 0xe99aae05}, {150, 0xf7bc67b1}, {151, 0xce843515}, {200, 0x6e2ce3fd},
                      {250, 0xa7f29361}, {326, 0x010c009d}});
    }

    // A second reference run matched passes 929 to 1127, across pass 1025, where the turn starts
    // over: pass 1126 shows what pass 102 did
    TEST_CASE("RUBBER2's turn repeats after 1024 passes, as its program's did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(61);
        check_frames(run, *effect, 70, {320, 400}, {},
                     {{928, 0xf055ba61}, {1023, 0x3accbbb5}, {1024, 0xdf362dc1}, {1025, 0x7bcacaf5},
                      {1125, 0xe99aae05}});
    }

    // Pressed, Enter does nothing, as the program read a key only once it was let go; let go, the
    // pass of the next retrace still shows, as the program read the key after it, then the screen
    // cleared, and the frames after it are a new run's from its first
    TEST_CASE("Enter, let go, ends it after the next pass, cleared, and it starts again") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(61);
        check_frames(run, *effect, 70, {320, 400},
                     {{150, neutrino::key::return_key}, {151, neutrino::key::return_key, true}},
                     {{149, 0xe85a6e09}, {150, 0xf7bc67b1}, {151, 0xce843515}, {152, 0xff8dcdc5}, {153, 0xff8dcdc5},
                      {201, 0x7539bd59}, {253, 0xd1ecc959}});
    }
}
