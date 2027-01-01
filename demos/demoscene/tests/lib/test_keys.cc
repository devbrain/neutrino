//
// The gallery's keys: a pair of keys held as an axis, the arrows as a direction on the screen, a
// count stepped by + and -, and a value stepped round its range.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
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

    neutrino::input_snapshot pressing(std::initializer_list <neutrino::key> keys) {
        neutrino::input_snapshot in;
        for (const neutrino::key k : keys) {
            in.set_key(k, neutrino::button_state{.pressed = true, .released = false, .held = true});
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

    TEST_CASE("held_axis: 1 while only plus is held, -1 while only minus is, 0 for both or neither") {
        using neutrino::key;
        CHECK(demoscene::held_axis(holding({}), key::s, key::w) == 0.0f);
        CHECK(demoscene::held_axis(holding({key::w}), key::s, key::w) == 1.0f);
        CHECK(demoscene::held_axis(holding({key::s}), key::s, key::w) == -1.0f);
        CHECK(demoscene::held_axis(holding({key::s, key::w}), key::s, key::w) == 0.0f);
        CHECK(demoscene::held_axis(holding({key::a, key::d}), key::s, key::w) == 0.0f);
        // A key pressed or released this frame but not held moves nothing
        neutrino::input_snapshot pressed;
        pressed.set_key(key::w, neutrino::button_state{.pressed = true, .released = false, .held = false});
        CHECK(demoscene::held_axis(pressed, key::s, key::w) == 0.0f);
    }

    TEST_CASE("held_plus_minus: + and - on the main row or the keypad") {
        using neutrino::key;
        CHECK(demoscene::held_plus_minus(holding({})) == 0.0f);
        CHECK(demoscene::held_plus_minus(holding({key::equals})) == 1.0f);
        CHECK(demoscene::held_plus_minus(holding({key::kp_plus})) == 1.0f);
        CHECK(demoscene::held_plus_minus(holding({key::equals, key::kp_plus})) == 1.0f);
        CHECK(demoscene::held_plus_minus(holding({key::minus})) == -1.0f);
        CHECK(demoscene::held_plus_minus(holding({key::kp_minus})) == -1.0f);
        CHECK(demoscene::held_plus_minus(holding({key::equals, key::kp_minus})) == 0.0f);
        CHECK(demoscene::held_plus_minus(holding({key::kp_plus, key::minus})) == 0.0f);
    }

    TEST_CASE("count_after_plus_minus: a step up on +, a step down on -, held within least and most") {
        using neutrino::key;
        const demoscene::plus_minus_params p{.step = 10, .least = 20, .most = 50};
        const auto after = [&p](const neutrino::input_snapshot& in, std::size_t count) {
            return demoscene::count_after_plus_minus(in, count, p);
        };
        CHECK(after(pressing({}), 30) == 30);
        CHECK(after(pressing({key::equals}), 30) == 40);
        CHECK(after(pressing({key::kp_plus}), 45) == 50);
        CHECK(after(pressing({key::minus}), 30) == 20);
        CHECK(after(pressing({key::kp_minus}), 25) == 20);
        CHECK(after(pressing({key::minus}), 20) == 20);
        // Both pressed: the step up first, held at the most, then the step down
        CHECK(after(pressing({key::equals, key::minus}), 30) == 30);
        CHECK(after(pressing({key::equals, key::minus}), 50) == 40);
        // Held from an earlier frame, not pressed in this one: no step
        CHECK(after(holding({key::equals}), 30) == 30);
    }

    TEST_CASE("cycle: the next value of 0 to count - 1, wrapping at both ends, for integers and enumerations") {
        static_assert(demoscene::cycle(1, 3) == 2);
        CHECK(demoscene::cycle(0, 3) == 1);
        CHECK(demoscene::cycle(2, 3) == 0);
        CHECK(demoscene::cycle(0, 3, -1) == 2);
        CHECK(demoscene::cycle(2, 3, -1) == 1);
        CHECK(demoscene::cycle(1, 4, 2) == 3);
        CHECK(demoscene::cycle(3, 4, 2) == 1);
        CHECK(demoscene::cycle(0, 1) == 0);
        // Unsigned: stepping back from 0 wraps to the last value, not past it
        CHECK(demoscene::cycle(std::size_t{0}, 4, -1) == 3u);
        CHECK(demoscene::cycle(std::uint8_t{3}, 4) == 0u);

        enum class mode { first, second, third, count };
        static_assert(demoscene::cycle(mode::first, mode::count) == mode::second);
        CHECK(demoscene::cycle(mode::third, mode::count) == mode::first);
        CHECK(demoscene::cycle(mode::first, mode::count, -1) == mode::third);
    }
}
