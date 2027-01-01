//
// The base of the gallery's own effects: the clock it keeps for them, and the frames it calls at
// a fixed rate.
//
#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include <gallery/canvas_effect.hh>
#include <neutrino/durations.hh>
#include <neutrino/input/input_snapshot.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// An effect that does nothing but tell its clock.
class clock_probe final : public demoscene::canvas_effect {
public:
    [[nodiscard]] float seconds() const noexcept { return time(); }

private:
    void step(float, const neutrino::input_snapshot&) override {}
    void draw() override {}
};

/// An effect that counts its steps and frames, and the steps each frame came after.
class frame_probe final : public demoscene::canvas_effect {
public:
    frame_probe() = default;
    explicit frame_probe(demoscene::frame_rate rate)
        : canvas_effect(rate) {}

    /// Starts the effect's clock again, as its R key would.
    void restart() noexcept { reset_time(); }

    int steps = 0;
    std::vector <int> steps_at_frame;

private:
    void step(float, const neutrino::input_snapshot&) override { ++steps; }
    void frame() override { steps_at_frame.push_back(steps); }
};

/// @p effect updated @p count times by @p seconds each.
void run_updates(demoscene::canvas_effect& effect, int count, float seconds) {
    const neutrino::input_snapshot in;
    for (int i = 0; i < count; ++i) {
        effect.update(neutrino::sim_duration(seconds), in);
    }
}

} // namespace

TEST_SUITE("demoscene::lib::canvas_effect") {
    TEST_CASE("time() keeps the seconds through three hours of 1/120 s updates") {
        launcher_run run({});                   // the canvas needs the application
        clock_probe effect;
        const neutrino::input_snapshot in;
        constexpr int updates = 3 * 3600 * 120;
        for (int i = 0; i < updates; ++i) {
            effect.update(neutrino::sim_duration(1.0f / 120.0f), in);
        }
        // Within two of a float's steps at 10800 s; a float's sum is about two minutes off
        CHECK(std::abs(effect.seconds() - 10800.0f) < 2e-3f);
    }

    TEST_CASE("an effect made without a rate has no frames") {
        launcher_run run({});
        frame_probe effect;
        run_updates(effect, 120, 1.0f / 120.0f);
        CHECK(effect.steps == 120);
        CHECK(effect.steps_at_frame.empty());
    }

    TEST_CASE("frame() runs its rate's times a second, each after the update's step()") {
        launcher_run run({});
        frame_probe sixty(demoscene::frame_rate{60});
        run_updates(sixty, 120, 1.0f / 120.0f);
        REQUIRE(sixty.steps_at_frame.size() == 60);
        // One frame every other update, each after that update's step
        CHECK(sixty.steps_at_frame.front() == 2);
        CHECK(sixty.steps_at_frame.back() == 120);

        // 70 a second over 120 updates: the fraction carried, not lost
        frame_probe seventy(demoscene::frame_rate{70});
        run_updates(seventy, 10 * 120, 1.0f / 120.0f);
        CHECK(seventy.steps_at_frame.size() == 700);
    }

    TEST_CASE("reset_time() starts the frames again as a fresh effect's") {
        launcher_run run({});
        frame_probe fresh(demoscene::frame_rate{60});
        run_updates(fresh, 1, 1.0f / 120.0f);
        CHECK(fresh.steps_at_frame.empty());    // half a frame owed

        frame_probe restarted(demoscene::frame_rate{60});
        run_updates(restarted, 3, 1.0f / 120.0f);
        REQUIRE(restarted.steps_at_frame.size() == 1);   // one frame, half of the next owed
        restarted.restart();
        run_updates(restarted, 1, 1.0f / 120.0f);
        CHECK(restarted.steps_at_frame.size() == 1);    // the half went with the restart
        run_updates(restarted, 1, 1.0f / 120.0f);
        CHECK(restarted.steps_at_frame.size() == 2);
    }

    TEST_CASE("a long update catches up 8 frames at most") {
        launcher_run run({});
        frame_probe effect(demoscene::frame_rate{60});
        run_updates(effect, 1, 1.0f);
        CHECK(effect.steps == 1);
        CHECK(effect.steps_at_frame == std::vector <int>(8, 1));
    }
}
