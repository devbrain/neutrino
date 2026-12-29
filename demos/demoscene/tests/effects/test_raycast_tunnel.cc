//
// Card 51, Raycast Tunnel: its frames against raycast-tunnel's, and its first ray.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include <effects/effect_base.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <tunnel_texture.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::raycast_tunnel") {
    TEST_CASE("the raycast tunnel draws what raycast-tunnel drew on the port's texture; Space changes the algorithm") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_card(51);
            REQUIRE(effect != nullptr);
            check_frames(run, *effect, 60, {320, 200}, {}, {{0, 0x121da2cf}, {60, 0x8ad6fb85}, {120, 0xa4a20a6d}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_card(51);
            check_frames(run, *effect, 60, {320, 200}, {{150, neutrino::key::space}, {300, neutrino::key::space}},
                         {{200, 0x24d5e8b9}, {399, 0x0efd795c}});
        }
    }

    TEST_CASE("the raycast tunnel's ray along the axis, cast on the first frame, reads texel 0") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(51);
        REQUIRE(effect != nullptr);
        step(*effect, 0, neutrino::key::space);  // every pixel, from the first frame on
        step(*effect, 1.5f / 60);                // the first: no time yet, the camera rolled only
        const std::vector <neutrino::color> pixels = drawn(run, *effect, {320, 200});
        const std::uint32_t c = demoscene::tunnel_texture::palette(0)[demoscene::tunnel_texture::make(2)[0]];
        CHECK(pixels[100 * 320 + 160] == neutrino::color(static_cast <std::uint8_t>(c >> 16),
                                                         static_cast <std::uint8_t>(c >> 8),
                                                         static_cast <std::uint8_t>(c)));
    }
}
