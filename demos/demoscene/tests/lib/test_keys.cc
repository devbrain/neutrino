//
// The gallery's keys: the arrows held as a direction on the screen.
//
#include <doctest/doctest.h>

#include <initializer_list>

#include <euler/vector/vector.hh>
#include <gallery/keys.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

namespace {
    neutrino::input_snapshot holding(std::initializer_list <neutrino::key> keys) {
        neutrino::input_snapshot in;
        for (const neutrino::key k : keys) {
            in.set_key(k, neutrino::button_state{.pressed = false, .released = false, .held = true});
        }
        return in;
    }

    bool is(const euler::vec2 <float>& v, float x, float y) {
        return v.x() == x && v.y() == y;
    }
}

TEST_SUITE("demoscene::lib::keys") {
    TEST_CASE("held_arrows: x from Left to Right, y from Up to Down, 0 on an axis held both ways or not at all") {
        using neutrino::key;
        CHECK(is(demoscene::held_arrows(holding({})), 0.0f, 0.0f));
        CHECK(is(demoscene::held_arrows(holding({key::right})), 1.0f, 0.0f));
        CHECK(is(demoscene::held_arrows(holding({key::left})), -1.0f, 0.0f));
        CHECK(is(demoscene::held_arrows(holding({key::down})), 0.0f, 1.0f));
        CHECK(is(demoscene::held_arrows(holding({key::up})), 0.0f, -1.0f));
        CHECK(is(demoscene::held_arrows(holding({key::left, key::right})), 0.0f, 0.0f));
        CHECK(is(demoscene::held_arrows(holding({key::up, key::down, key::right})), 1.0f, 0.0f));
        CHECK(is(demoscene::held_arrows(holding({key::right, key::up})), 1.0f, -1.0f));
        // The other keys are no arrows
        CHECK(is(demoscene::held_arrows(holding({key::w, key::s, key::a, key::d})), 0.0f, 0.0f));
    }
}
