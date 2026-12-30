//
// The base of the gallery's own effects: the clock it keeps for them.
//
#include <doctest/doctest.h>

#include <cmath>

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
}
