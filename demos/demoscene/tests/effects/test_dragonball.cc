//
// Card 59, Dragonball: BALL's frames against its program's, with its keys.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// The keys of the reference run, every other frame: 20 +, 15 -, 41 , and 41 .
std::vector <frame_key> ball_keys() {
    std::vector <frame_key> keys;
    const auto press = [&keys](int from, int to, neutrino::key key) {
        for (int frame = from; frame <= to; frame += 2) {
            keys.push_back({frame, key});
        }
    };
    press(449, 487, neutrino::key::equals);
    press(519, 547, neutrino::key::minus);
    press(599, 679, neutrino::key::comma);
    press(699, 779, neutrino::key::period);
    return keys;
}

/// What @p effect draws after @p frames frames with @p keys pressed.
std::vector <neutrino::color> drawn_after(launcher_run& run, demoscene::effect_base& effect,
                                    const std::vector <frame_key>& keys, int frames) {
    for (int frame = 0; frame < frames; ++frame) {
        std::optional <neutrino::key> key;
        for (const frame_key& k : keys) {
            if (k.frame == frame) {
                key = k.key;
            }
        }
        step_frame(effect, 70, frame, key);
    }
    return drawn(run, effect, {320, 200});
}

/// The hash of what @p effect draws after @p frames frames with @p keys pressed.
std::uint32_t after(launcher_run& run, demoscene::effect_base& effect, const std::vector <frame_key>& keys,
                    int frames) {
    return fnv1a(drawn_after(run, effect, keys, frames));
}

} // namespace

TEST_SUITE("demoscene::effects::dragonball") {
    // Compared over the reference run's 899 passes, the port matched every one: the ball growing
    // for 379 passes, then each key's change, the disc shrinking and growing by its own counters
    TEST_CASE("BALL grows, then draws more or fewer spikes and comes nearer or goes farther, as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(59);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, ball_keys(),
                     {{0, 0x8bfcb755}, {1, 0xec52b36d}, {100, 0xd690ecf8}, {378, 0xc0c0d83a}, {379, 0xba7c0643},
                      {449, 0x1020b48a}, {470, 0x7b58f4a7}, {488, 0x9fcc0a53}, {519, 0x03f30aae}, {548, 0x0b272484},
                      {600, 0xd029ca9f}, {640, 0x6780fabf}, {680, 0x9c7600f3}, {700, 0x1dd1ea3e}, {740, 0x0769fa0f},
                      {780, 0x4e341441}, {899, 0x3fc037be}});
    }

    // A second reference run pressed + once a pass from pass 449 until all 1024 spikes showed; the
    // port matched its last 200 passes
    TEST_CASE("BALL draws all 1024 spikes as its program did") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(59);
        std::vector <frame_key> keys;
        for (int frame = 449; frame <= 1408; ++frame) {
            keys.push_back({frame, neutrino::key::equals});
        }
        check_frames(run, *effect, 70, {320, 200}, keys,
                     {{1299, 0x9d821f08}, {1350, 0xda1acdca}, {1408, 0x95591c2c}, {1409, 0xaa5dd253},
                      {1450, 0x6f32155b}, {1498, 0x9e10160f}});
    }

    TEST_CASE("keys pressed while the ball grows wait in a buffer of 15, read one a pass after it") {
        launcher_run run({});
        // 20 + pressed during the opening: the first 15 are kept, so 79 spikes after 15 passes
        const std::unique_ptr <demoscene::effect_base> early = make_card(59);
        std::vector <frame_key> pressed;
        for (int frame = 100; frame < 140; frame += 2) {
            pressed.push_back({frame, neutrino::key::equals});
        }
        // 15 + pressed one a pass after the opening: the same 79 spikes after the same passes
        const std::unique_ptr <demoscene::effect_base> late = make_card(59);
        std::vector <frame_key> paced;
        for (int frame = 379; frame < 394; ++frame) {
            paced.push_back({frame, neutrino::key::equals});
        }
        const std::uint32_t waited = after(run, *early, pressed, 420);
        const std::uint32_t one_by_one = after(run, *late, paced, 420);
        CHECK(waited == one_by_one);
        // and not the 84 all 20 would give, nor the 64 of none
        const std::unique_ptr <demoscene::effect_base> twenty = make_card(59);
        std::vector <frame_key> all;
        for (int frame = 379; frame < 399; ++frame) {
            all.push_back({frame, neutrino::key::equals});
        }
        CHECK(after(run, *twenty, all, 420) != waited);
        const std::unique_ptr <demoscene::effect_base> none = make_card(59);
        CHECK(after(run, *none, {}, 420) != waited);
    }

    TEST_CASE("the keypad's + and - are the program's + and -") {
        launcher_run run({});
        const auto one = [&run](neutrino::key key) {
            const std::unique_ptr <demoscene::effect_base> effect = make_card(59);
            return after(run, *effect, {{379, key}, {380, key}}, 400);
        };
        CHECK(one(neutrino::key::kp_plus) == one(neutrino::key::equals));
        CHECK(one(neutrino::key::kp_minus) == one(neutrino::key::minus));
        CHECK(one(neutrino::key::kp_plus) != one(neutrino::key::kp_minus));
    }

    TEST_CASE("the keys stop at their limits: 1 and 1024 spikes, dist 2953 and 1") {
        launcher_run run({});
        // presses of a key, one a pass from the first after the opening, then of a second key
        const auto pressing = [&run](neutrino::key key, int presses, int frames, neutrino::key then = {},
                                     int then_presses = 0) {
            std::vector <frame_key> keys;
            for (int frame = 379; frame < 379 + presses; ++frame) {
                keys.push_back({frame, key});
            }
            for (int frame = 379 + presses; frame < 379 + presses + then_presses; ++frame) {
                keys.push_back({frame, then});
            }
            const std::unique_ptr <demoscene::effect_base> effect = make_card(59);
            return after(run, *effect, keys, frames);
        };
        // 63 - leave one spike, and more change nothing
        CHECK(pressing(neutrino::key::minus, 63, 460) == pressing(neutrino::key::minus, 70, 460));
        CHECK(pressing(neutrino::key::minus, 62, 460) != pressing(neutrino::key::minus, 63, 460));
        // 960 + give all 1024, and more change nothing
        CHECK(pressing(neutrino::key::equals, 960, 1350) == pressing(neutrino::key::equals, 970, 1350));
        // after the opening dist is 2953, past its cap, and the disc at its 54: . changes nothing
        CHECK(pressing(neutrino::key::period, 1, 400) == pressing(neutrino::key::period, 0, 400));
        // 369 , bring dist from 2953 to 1 and a 370th changes nothing, so 10 . after either give 81;
        // under 29 every end shows at the centre, so the . are what show dist
        CHECK(pressing(neutrino::key::comma, 369, 780, neutrino::key::period, 10) ==
              pressing(neutrino::key::comma, 370, 780, neutrino::key::period, 10));
        CHECK(pressing(neutrino::key::comma, 330, 770) != pressing(neutrino::key::comma, 331, 770));
    }

    TEST_CASE("the disc shrinks on a , read on a pass that is a multiple of 7, down to a pixel of colour 1") {
        launcher_run run({});
        // 53 , each on such a pass, from 54 to 1; only a spike within about a degree of the line
        // of sight reaches the centre's pixels
        std::vector <frame_key> keys;
        for (int frame = 385; frame <= 385 + 52 * 7; frame += 7) {
            keys.push_back({frame, neutrino::key::comma});
        }
        const std::unique_ptr <demoscene::effect_base> effect = make_card(59);
        const std::vector <neutrino::color> px = drawn_after(run, *effect, keys, 760);
        const auto at = [&px](int x, int y) { return px[static_cast <std::size_t>(y * 320 + x)]; };
        CHECK(at(159, 99) == neutrino::from_vga6(20, 40, 35));
        CHECK(at(160, 100) == neutrino::color(0, 0, 0));
        // the same presses a pass later shrink nothing, so the disc still fills the centre
        std::vector <frame_key> late;
        for (const frame_key& k : keys) {
            late.push_back({k.frame + 1, k.key});
        }
        const std::unique_ptr <demoscene::effect_base> missed = make_card(59);
        const std::vector <neutrino::color> filled = drawn_after(run, *missed, late, 760);
        CHECK(filled[static_cast <std::size_t>(100 * 320 + 160)] == neutrino::from_vga6(20, 40, 35));
    }
}
