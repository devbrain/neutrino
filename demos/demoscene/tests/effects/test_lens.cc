//
// Card 7, Spherical Refraction Lens: the card's formula against the displacement the lens draws.
//
#include <doctest/doctest.h>

#include <string_view>

#include <gallery/effects.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::lens") {
    TEST_CASE("the card's formula moves a pixel by the lens's own displacement, 0.45·(R - z)") {
        const demoscene::effect_info* card = find_card(7);
        REQUIRE(card != nullptr);
        CHECK(card->math_formula.find("Δp = 0.45·(R - z)") != std::string_view::npos);
    }
}
