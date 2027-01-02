//
// Card 65, Fonts of the DOS Era: the keys stepping through the 139 fonts and their libraries,
// and the characters drawn in a ramp of palette entries, whole pixels for bitmap fonts and
// shades at the edges of antialiased ones.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

#include <gallery/effect_base.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {
    constexpr neutrino::dim screen{320, 200};
    constexpr int header_rows = 51;   // the library, the font, its place and its credit
    constexpr int table_top = 56;     // the font's characters, to the rule above the scroller
    constexpr int table_bottom = 164;

    // What the effect shows now, drawn whole.
    std::vector <neutrino::color> picture(launcher_run& run, demoscene::effect_base& effect) {
        return drawn(run, effect, screen);
    }

    // Rows [first, end) of a picture of the screen.
    std::vector <neutrino::color> rows(const std::vector <neutrino::color>& p, int first, int end) {
        return {p.begin() + first * screen.width, p.begin() + end * screen.width};
    }

    // The header's hash: which font is shown, whatever the time.
    std::uint32_t header(launcher_run& run, demoscene::effect_base& effect) {
        return fnv1a(rows(picture(run, effect), 0, header_rows));
    }

    // The colours of the characters' rows.
    std::set <std::tuple <int, int, int>> table_colours(launcher_run& run, demoscene::effect_base& effect) {
        std::set <std::tuple <int, int, int>> out;
        for (const neutrino::color& c : rows(picture(run, effect), table_top, table_bottom)) {
            out.insert({c.r, c.g, c.b});
        }
        return out;
    }

    void press(demoscene::effect_base& effect, neutrino::key k, int times = 1) {
        for (int i = 0; i < times; ++i) {
            step(effect, 0.01f, k);
        }
    }
}

TEST_SUITE("demoscene::effects::dos_fonts") {
    TEST_CASE("Right and Left step through the 139 fonts, Down and Up to a library's first, round the ends") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(65);
        REQUIRE(effect != nullptr);
        const auto first = header(run, *effect);  // the BIOS's CGA 8x8

        press(*effect, neutrino::key::right);
        CHECK(header(run, *effect) != first);
        press(*effect, neutrino::key::left);
        CHECK(header(run, *effect) == first);

        // Left from the first font: Pix2's SMALL, the last; Up from it: Pix2's first, the same
        press(*effect, neutrino::key::left);
        const auto last = header(run, *effect);
        press(*effect, neutrino::key::right);
        CHECK(header(run, *effect) == first);
        press(*effect, neutrino::key::up);
        CHECK(header(run, *effect) == last);

        // Down from Pix2 comes round to the BIOS; Down from there: XLIB's first, three Rights on
        press(*effect, neutrino::key::down);
        CHECK(header(run, *effect) == first);
        press(*effect, neutrino::key::down);
        const auto xlib = header(run, *effect);
        press(*effect, neutrino::key::r);
        press(*effect, neutrino::key::right, 3);
        CHECK(header(run, *effect) == xlib);

        // Each font shows its own header, and the 139th Right comes back to the first
        press(*effect, neutrino::key::r);
        std::set <std::uint32_t> seen{first};
        for (int i = 1; i < 139; ++i) {
            press(*effect, neutrino::key::right);
            seen.insert(header(run, *effect));
        }
        CHECK(seen.size() == 139);
        press(*effect, neutrino::key::right);
        CHECK(header(run, *effect) == first);

        // R goes back to the first font from anywhere, and starts the card again: from then on
        // it draws what a fresh card does, its scroller's ink of the same hue
        step(*effect, 3.0f);
        press(*effect, neutrino::key::down, 4);
        press(*effect, neutrino::key::r);
        CHECK(header(run, *effect) == first);
        const std::unique_ptr <demoscene::effect_base> fresh = make_card(65);
        step(*fresh, 0.0f);
        step(*effect, 2.0f);
        step(*fresh, 2.0f);
        CHECK(fnv1a(picture(run, *effect)) == fnv1a(picture(run, *fresh)));
    }

    TEST_CASE("a bitmap font's glyphs are whole pixels of the ink; HYENA's and LITTN2's edges are its shades") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(65);
        REQUIRE(effect != nullptr);
        const std::set <std::tuple <int, int, int>> cga = table_colours(run, *effect);
        CHECK(cga == std::set <std::tuple <int, int, int>>{{0, 0, 40}, {255, 255, 255}});

        press(*effect, neutrino::key::down, 4);   // GrafX's ANTIQUE
        CHECK(table_colours(run, *effect).size() == 2);
        press(*effect, neutrino::key::right, 11); // HYENA
        const std::set <std::tuple <int, int, int>> hyena = table_colours(run, *effect);
        CHECK(hyena.size() > 8);
        press(*effect, neutrino::key::right, 4);  // LITTN2
        const std::set <std::tuple <int, int, int>> littn2 = table_colours(run, *effect);
        CHECK(littn2.size() > 8);
        // Every shade lies between the background and white, a step of the ramp
        for (const auto& shades : {hyena, littn2}) {
            for (const auto& [r, g, b] : shades) {
                CHECK(r == g);
                CHECK(b >= 40);
                CHECK(r <= b);
            }
        }
    }

    TEST_CASE("the frames: the CGA's, XLIB's TINY4 and SMALTHIN, Chen's 2424ROUD and GrafX's HYENA") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(65);
        std::vector <frame_key> keys{{300, neutrino::key::down}, {500, neutrino::key::right},
                                     // Down to Chen's and Cyest Graph's first, Left to Chen's last
                                     {600, neutrino::key::down}, {601, neutrino::key::down},
                                     {602, neutrino::key::left},
                                     // Down to Cyest Graph's and GrafX's first, then 11 Rights
                                     {1000, neutrino::key::down}, {1001, neutrino::key::down}};
        for (int i = 0; i < 11; ++i) {
            keys.push_back({1002 + i, neutrino::key::right});
        }
        // 2424ROUD's scroller has only its capitals, digits and spaces; HYENA's characters go up
        check_frames(run, *effect, 60, screen, keys,
                     {{1, 0xeb1c98d8}, {299, 0xefac7733}, {420, 0x80782889}, {900, 0xe9949457},
                      {1400, 0xfb7b08a7}});
    }
}
