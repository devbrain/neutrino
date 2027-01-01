//
// Card 10, DYPP Sinus Scroller: the programs Space cycles, and the scrollers' frames against their
// programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::dypp") {
    TEST_CASE("Space cycles the gallery's own, DYCP, SCR_SIN, GRAPHSCR, VGASCROL and SCR_VGA, each with its texts") {
        launcher_run run({});
        CHECK(check_variants(10, {"The gallery's own", "DYCP:", "SCR_SIN:", "GRAPHSCR:", "VGASCROL:", "SCR_VGA:"})
              == variants_shown{.formulas = 6, .files = 6});
    }

    TEST_CASE("DYCP, SCR_SIN, GRAPHSCR, VGASCROL and SCR_VGA draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 1);  // DYCP
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xe21c5aa7}, {350, 0x1ae89dc7}, {692, 0x877c0b17}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 2);  // SCR_SIN
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf5caf5c5}, {600, 0x948bfce6}, {1199, 0x1b10d594}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 3);  // GRAPHSCR
            // frame 1000 is past the text's end, where the scroll starts it again
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{1, 0x01ea0a5d}, {300, 0x341649c5}, {592, 0x2cd8951b}, {1000, 0x048b2bd7}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 4);  // VGASCROL
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x98a0e1f5}, {300, 0x9af991b8}, {592, 0x70f4def0}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 5);  // SCR_VGA
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf5caf5c5}, {450, 0xce462fe4}, {899, 0x1991caf5}});
        }
    }
}
