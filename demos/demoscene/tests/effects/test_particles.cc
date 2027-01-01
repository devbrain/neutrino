//
// Card 50, Particles: the programs Space cycles, and the explosions' and flows' frames against
// their programs'.
//
#include <doctest/doctest.h>

#include <memory>

#include <gallery/effect_base.hh>
#include <effects/particles/particles.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

// Each reference run: the original built and run with its frames timed as the port times them
// (Gardhage's with his library, rand() from seed 1, 0 s then 1/60 s a frame; Turpeau's on his
// framework with its clock at 70 frames a second, or the older one's at 60), every frame of it
// matched by the port in a run of 300 to 500 frames.
TEST_SUITE("demoscene::effects::particles") {
    TEST_CASE("Space cycles particles.cpp and particle, each with its formula and description") {
        launcher_run run({});
        CHECK(check_variants(50, {"particles.cpp:", "particle:"}) == variants_shown{.formulas = 2, .files = 2});
    }

    TEST_CASE("Gardhage's explosions draw what particles.cpp drew, a frame a retrace of 60 Hz") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_exploding_particles();
        check_frames(run, *effect, 60, {320, 240}, {},
                     {{0, 0x6c85b8ad}, {60, 0x83f686dd}, {120, 0xa554a049}, {399, 0xb8cbcb75}});
    }

    TEST_CASE("Turpeau's flows draw what particle drew; D changes the drawing and M the flow") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200}, {}, {{70, 0x44a5504a}, {140, 0x0e46a1a2}, {399, 0xa6b8e334}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::d}}, {{200, 0x08433da1}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200},
                         {{0, neutrino::key::d}, {1, neutrino::key::d}, {2, neutrino::key::m}},
                         {{100, 0xdf197282}, {399, 0x001f7023}});
        }
    }
}
