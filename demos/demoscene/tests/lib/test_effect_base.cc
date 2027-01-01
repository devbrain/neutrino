//
// What an effect tells of itself by default: no formula or description of its own, and the
// source file of the class that made it, from the demoscene's directory.
//
#include <doctest/doctest.h>

#include <string_view>

#include <gallery/effect_base.hh>
#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>

#include "effect_base_between.hh"

namespace {

class plain_effect final : public demoscene::effect_base {
public:
    void update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}
    void render(const neutrino::rect&) override {}
};

class made_through final : public demoscene::test::effect_base_between {
public:
    void update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}
    void render(const neutrino::rect&) override {}
};

} // namespace

TEST_SUITE("demoscene::lib::effect_base") {
    TEST_CASE("an effect names no formula or description of its own, and its class's source file") {
        const plain_effect plain;
        CHECK(plain.math_formula().empty());
        CHECK(plain.description().empty());
        CHECK(plain.source_file() == "tests/lib/test_effect_base.cc");
        CHECK(made_through{}.source_file() == "tests/lib/test_effect_base.cc");
    }
}
