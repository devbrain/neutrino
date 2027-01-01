//
// The variants a card cycles on Space: what the variant shown is passed, and when variants are made
// and go.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <gallery/effect_base.hh>
#include <gallery/variants_effect.hh>
#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

// A variant that tells what is done to it, for variants_effect.
struct probe_log {
    int alive = 0;
    int most_alive = 0;
    std::vector <std::string> calls;
};
probe_log g_probes;

constexpr std::array <std::string_view, 3> probe_formulas = {"f0", "f1", "f2"};
constexpr std::array <std::string_view, 3> probe_descriptions = {"d0", "d1", "d2"};
constexpr std::array <std::string_view, 3> probe_files = {"s0", "s1", "s2"};

class probe_effect final : public demoscene::effect_base {
public:
    explicit probe_effect(int id) : m_id(id) {
        ++g_probes.alive;
        g_probes.most_alive = std::max(g_probes.most_alive, g_probes.alive);
        g_probes.calls.push_back("make " + std::to_string(m_id));
    }
    ~probe_effect() override {
        --g_probes.alive;
        g_probes.calls.push_back("destroy " + std::to_string(m_id));
    }
    probe_effect(const probe_effect&) = delete;
    probe_effect& operator=(const probe_effect&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        g_probes.calls.push_back("update " + std::to_string(m_id) + " " + std::to_string(dt.count()) +
                                 (in.pressed(neutrino::key::space) || in.held(neutrino::key::space) ||
                                          in.released(neutrino::key::space) ? " space" : "") +
                                 (in.pressed(neutrino::key::c) ? " c" : ""));
    }
    void render(const neutrino::rect& viewport) override {
        g_probes.calls.push_back("render " + std::to_string(m_id) + " " + std::to_string(viewport.w));
    }
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return probe_formulas[static_cast <std::size_t>(m_id)];
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return probe_descriptions[static_cast <std::size_t>(m_id)];
    }
    [[nodiscard]] std::string_view source_file() const noexcept override {
        return probe_files[static_cast <std::size_t>(m_id)];
    }

private:
    int m_id;
};

template <int Id>
std::unique_ptr <demoscene::effect_base> make_probe() {
    return std::make_unique <probe_effect>(Id);
}

std::unique_ptr <demoscene::effect_base> make_failing() {
    throw std::runtime_error("no such variant");
}

std::unique_ptr <demoscene::effect_base> make_nothing() {
    return nullptr;
}

} // namespace

TEST_SUITE("demoscene::lib::variants_effect") {
    TEST_CASE("it shows the first variant and passes update, render, formula, description and source file to it") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 0"});
        variants.update(neutrino::sim_duration(0.25f), neutrino::input_snapshot{});
        variants.render(neutrino::rect{0, 0, 640, 400});
        CHECK(g_probes.calls == std::vector <std::string>{"make 0", "update 0 0.250000", "render 0 640"});
        CHECK(variants.math_formula() == "f0");
        CHECK(variants.description() == "d0");
        CHECK(variants.source_file() == "s0");
        step(variants, 0.5f, neutrino::key::c);   // another key is the variant's
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls.back() == "update 0 0.500000 c");
    }

    TEST_CASE("Space shows the next variant, around the end; the one left goes before the next is made") {
        g_probes = {};
        {
            demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
            step(variants, 0.5f, neutrino::key::space);
            CHECK(variants.shown() == 1);
            CHECK(g_probes.calls == std::vector <std::string>{"make 0", "destroy 0", "make 1", "update 1 0.500000"});
            variants.render(neutrino::rect{0, 0, 320, 200});
            CHECK(g_probes.calls.back() == "render 1 320");
            CHECK(variants.math_formula() == "f1");
            CHECK(variants.description() == "d1");
            CHECK(variants.source_file() == "s1");
            step(variants, 0.5f, neutrino::key::space);
            CHECK(variants.shown() == 2);
            CHECK(variants.math_formula() == "f2");
            CHECK(variants.source_file() == "s2");
            step(variants, 0.5f, neutrino::key::space);
            CHECK(variants.shown() == 0);
            CHECK(variants.description() == "d0");
            CHECK(g_probes.alive == 1);
        }
        CHECK(g_probes.alive == 0);
        CHECK(g_probes.most_alive == 1);
    }

    TEST_CASE("one variant: Space makes it again") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <1>});
        step(variants, 0.5f, neutrino::key::space);
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 1", "destroy 1", "make 1", "update 1 0.500000"});
    }

    TEST_CASE("a variant never sees Space, held, pressed or let go: it is the card's") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>});
        for (const neutrino::button_state space : {neutrino::button_state{.held = true},
                                                   neutrino::button_state{.released = true}}) {
            neutrino::input_snapshot in;
            in.set_key(neutrino::key::space, space);
            variants.update(neutrino::sim_duration(0.5f), in);
            CHECK(variants.shown() == 0);
            CHECK(g_probes.calls.back() == "update 0 0.500000");
        }
    }

    TEST_CASE("what a maker throws passes through") {
        demoscene::variants_effect variants({make_probe <0>, make_failing});
        CHECK_THROWS_AS(step(variants, 0.5f, neutrino::key::space), std::runtime_error);
    }

    TEST_CASE("no variants, an empty maker, or a maker that makes no effect is an error") {
        CHECK_THROWS_AS(demoscene::variants_effect({}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_probe <0>, nullptr}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_nothing}), std::logic_error);
        demoscene::variants_effect variants({make_probe <0>, make_nothing});
        CHECK_THROWS_AS(step(variants, 0.5f, neutrino::key::space), std::logic_error);
    }
}
