//
// Tests for neutrino's line_style and its internal mapping to sdlpp's (video/line_style_sdl.hh).
//
#include <doctest/doctest.h>

#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/line_style.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "video/sdl/line_style_sdl.hh"

#include <array>
#include <limits>

using namespace neutrino;
using neutrino::detail::from_sdl_line;
using neutrino::detail::to_sdl_line;

namespace {
    // One style of each pattern, with lengths that differ from the defaults.
    constexpr std::array STYLES{
        line_style::solid(),
        line_style::dashed(3.0f, 5.0f),
        line_style::dotted(6.0f),
    };

    // A horizontal line from x = 0 to x = 24 on row 1 of a transparent 32 x 4 target, drawn
    // in white with @p style; returns whether the pixel at (x, 1) is lit.
    [[nodiscard]] std::array <bool, 25> draw_row(const line_style& style) {
        auto t = texture::create(dim{32, 4}, texture_access::target);
        REQUIRE(t.has_value());
        t->compose([&] {
            set_line_style(style);
            draw_line(0, 1, 24, 1, colors::white);
        }, colors::transparent);
        const image img = t->to_image();
        std::array <bool, 25> lit{};
        for (int x = 0; x <= 24; ++x) {
            const auto px = img.get_pixel(x, 1);
            REQUIRE(px.has_value());
            lit[static_cast <std::size_t>(x)] = px->a != 0;
        }
        return lit;
    }
}

TEST_SUITE("neutrino::line_style") {
    TEST_CASE("the factories set the pattern and its lengths") {
        CHECK(line_style{} == line_style::solid());
        CHECK(line_style::solid().pattern == line_pattern::solid);

        const auto d = line_style::dashed(3.0f, 5.0f);
        CHECK(d.pattern == line_pattern::dashed);
        CHECK(d.dash == 3.0f);
        CHECK(d.gap == 5.0f);

        const auto o = line_style::dotted(6.0f);
        CHECK(o.pattern == line_pattern::dotted);
        CHECK(o.spacing == 6.0f);

        CHECK(line_style::dashed() == line_style::dashed(8.0f, 8.0f));   // sdlpp's defaults
        CHECK(line_style::dotted() == line_style::dotted(4.0f));

        CHECK(line_style{}.offset == 0.0f);
        CHECK(line_style::dashed(3.0f, 5.0f, 2.5f).offset == 2.5f);
        CHECK(line_style::dotted(6.0f, -1.0f).offset == -1.0f);
        CHECK(line_style::dashed(3.0f, 5.0f) == line_style::dashed(3.0f, 5.0f, 0.0f));
        CHECK_FALSE(line_style::dashed(3.0f, 5.0f) == line_style::dashed(3.0f, 5.0f, 1.0f));
    }

    TEST_CASE("every pattern maps to sdlpp's and back with its lengths") {
        CHECK(to_sdl_line(line_style::solid()).type == sdlpp::line_style_type::solid);
        CHECK(to_sdl_line(line_style::dashed()).type == sdlpp::line_style_type::dashed);
        CHECK(to_sdl_line(line_style::dotted()).type == sdlpp::line_style_type::dotted);

        const auto sdl = to_sdl_line(line_style::dashed(3.0f, 5.0f));
        CHECK(sdl.dash == 3.0f);
        CHECK(sdl.gap == 5.0f);
        CHECK(to_sdl_line(line_style::dotted(6.0f)).spacing == 6.0f);

        for (const auto& style : STYLES) {
            CHECK(from_sdl_line(to_sdl_line(style)) == style);
        }
        CHECK(from_sdl_line(sdlpp::line_style::dashed(2.0f, 7.0f)) == line_style::dashed(2.0f, 7.0f));

        CHECK(to_sdl_line(line_style::dashed(3.0f, 5.0f, 2.0f)).offset == 2.0f);
        CHECK(to_sdl_line(line_style::dotted(6.0f, -3.0f)).offset == -3.0f);
        CHECK(from_sdl_line(sdlpp::line_style::dotted(6.0f, 1.5f)) == line_style::dotted(6.0f, 1.5f));
    }

    TEST_CASE("set_line_style reaches the renderer; get_line_style reads it back") {
        test::test_application app("line style state");
        CHECK(get_line_style() == line_style::solid());                  // the renderer's default
        for (const auto& style : STYLES) {
            set_line_style(style);
            CHECK(get_line_style() == style);
        }
        set_line_style(line_style::solid());
    }

    TEST_CASE("draw_line draws the pattern that was set") {
        test::test_application app("line style pixels");

        const auto solid = draw_row(line_style::solid());
        CHECK(solid[2]);
        CHECK(solid[6]);

        // Dashes of 4 every 8 pixels: [0, 4], [8, 12], [16, 20], [24, 24].
        const auto dashed = draw_row(line_style::dashed(4.0f, 4.0f));
        CHECK(dashed[2]);
        CHECK_FALSE(dashed[6]);                                          // inside the first gap
        CHECK(dashed[10]);
        CHECK_FALSE(dashed[14]);

        // A dot every 4 pixels: 0, 4, 8, ...
        const auto dotted = draw_row(line_style::dotted(4.0f));
        CHECK(dotted[4]);
        CHECK(dotted[8]);
        CHECK_FALSE(dotted[2]);
        CHECK_FALSE(dotted[6]);

        set_line_style(line_style::solid());
    }

    TEST_CASE("draw_line starts the pattern the offset into it") {
        test::test_application app("line style offset pixels");

        // Dashes of 4 every 8, 2 in: [0, 2], [6, 10], [14, 18], [22, 24].
        const auto dashed = draw_row(line_style::dashed(4.0f, 4.0f, 2.0f));
        CHECK(dashed[0]);
        CHECK(dashed[1]);
        CHECK_FALSE(dashed[3]);
        CHECK_FALSE(dashed[4]);
        CHECK(dashed[7]);
        CHECK(dashed[8]);
        CHECK_FALSE(dashed[11]);
        CHECK(draw_row(line_style::dashed(4.0f, 4.0f, -6.0f)) == dashed);   // modulo the period
        CHECK(draw_row(line_style::dashed(4.0f, 4.0f, 8.0f)) == draw_row(line_style::dashed(4.0f, 4.0f)));

        // A dot every 4, 1 in: 3, 7, 11, ...
        const auto dotted = draw_row(line_style::dotted(4.0f, 1.0f));
        CHECK(dotted[3]);
        CHECK(dotted[7]);
        CHECK(dotted[11]);
        CHECK_FALSE(dotted[0]);
        CHECK_FALSE(dotted[4]);

        set_line_style(line_style::solid());
    }

    TEST_CASE("a line style's lengths are finite and at least one pixel") {
        test::test_application app("line style lengths");
        constexpr float inf = std::numeric_limits <float>::infinity();
        constexpr float nan = std::numeric_limits <float>::quiet_NaN();
        const std::array bad{
            line_style::dashed(0.5f, 4.0f), line_style::dashed(4.0f, 0.0f), line_style::dashed(inf, 4.0f),
            line_style::dashed(4.0f, nan), line_style::dotted(0.999f), line_style::dotted(-4.0f),
            line_style::dotted(nan),
        };
        for (const line_style& style : bad) {
            CHECK_THROWS_WITH(set_line_style(style), doctest::Contains("at least one pixel"));
            CHECK(get_line_style() == line_style::solid());
            painter_state s = get_painter_state();
            s.line = style;
            CHECK_THROWS(push_state(s));
            CHECK_THROWS([&] { auto scope = scoped_state(s); }());
            CHECK_THROWS(pop_state());                                   // nothing was pushed
        }

        // A dashed or dotted style's offset is finite.
        for (const line_style& style : {line_style::dashed(4.0f, 4.0f, nan), line_style::dotted(4.0f, inf),
                                        line_style::dashed(4.0f, 4.0f, -inf)}) {
            CHECK_THROWS_WITH(set_line_style(style), doctest::Contains("offset must be finite"));
            CHECK(get_line_style() == line_style::solid());
            painter_state s = get_painter_state();
            s.line = style;
            CHECK_THROWS(push_state(s));
        }

        // The lengths a pattern does not use are not read; one pixel is enough.
        line_style solid = line_style::solid();
        solid.dash = 0.0f;
        solid.gap = nan;
        solid.spacing = -1.0f;
        CHECK_NOTHROW(set_line_style(solid));
        line_style dotted = line_style::dotted(1.0f);
        dotted.dash = 0.0f;
        CHECK_NOTHROW(set_line_style(dotted));
        CHECK_NOTHROW(set_line_style(line_style::dashed(1.0f, 1.0f)));
        set_line_style(line_style::solid());
    }
}
