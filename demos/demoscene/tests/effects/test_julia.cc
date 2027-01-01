//
// Card 11, Realtime Julia Fractal: the programs Space cycles, FRACZOOM's playback, and
// mandelbrot.cpp's frames against its program's.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::julia") {
    TEST_CASE("Space cycles the gallery's own Julia set, FRACZOOM and mandelbrot.cpp, each with its formula and "
              "description") {
        launcher_run run({});
        CHECK(check_variants(11, {"The gallery's own:", "FRACZOOM:", "mandelbrot.cpp:"})
              == variants_shown{.formulas = 3, .files = 3});
    }

    // FRACZOOM drew as fast as the PC went; here it draws a column a retrace, so its playback is
    // checked.
    TEST_CASE("FRACZOOM plays its program's six pictures back and forth; mandelbrot.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(11, 1);  // FRACZOOM
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{1921, 0xe0c3ace3}, {1925, 0xdb7bcf9f}, {1926, 0x0a8344c5}, {1931, 0xe0c3ace3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(11, 2);  // mandelbrot.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x20c16c0d}, {150, 0xaf803b04}, {299, 0xc29d80f6}});
        }
    }
}
