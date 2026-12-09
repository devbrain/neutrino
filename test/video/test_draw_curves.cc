//
// Curves as points (painter.md §2.17, R58): the flattening itself is euler's (euler/geometry) and
// tested there; here, that neutrino hands it render positions both ways, keeps the conventions
// (angles clockwise on screen, a closed curve's first point not repeated) and checks its input.
//

#include <doctest/doctest.h>

#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_lines.hh>

#include <cmath>
#include <limits>
#include <vector>

using namespace neutrino;

namespace {
    constexpr float not_a_number = std::numeric_limits <float>::quiet_NaN();
    constexpr float infinity = std::numeric_limits <float>::infinity();

    bool close_to(render_pos a, render_pos b) {
        return std::abs(a.x - b.x) < 1e-3f && std::abs(a.y - b.y) < 1e-3f;
    }

    bool contains(const std::vector <render_pos>& points, render_pos p) {
        for (const render_pos& q : points) {
            if (q.x == p.x && q.y == p.y) {
                return true;
            }
        }
        return false;
    }
}

TEST_SUITE("neutrino::video::draw_curves") {
    // No test application: the curves need no scene.

    TEST_CASE("Bézier curves run from end to end, more points for a finer tolerance") {
        const render_pos p0{2, 30};
        const render_pos p1{30, 30};
        const auto q = quadratic_bezier(p0, render_pos{16, 0}, p1);
        REQUIRE(q.size() > 2);
        CHECK(close_to(q.front(), p0));
        CHECK(close_to(q.back(), p1));
        CHECK(quadratic_bezier(p0, render_pos{16, 0}, p1, 0.05f).size() > q.size());

        const auto c = cubic_bezier(p0, render_pos{2, 0}, render_pos{30, 0}, p1);
        REQUIRE(c.size() > 2);
        CHECK(close_to(c.front(), p0));
        CHECK(close_to(c.back(), p1));
    }

    TEST_CASE("catmull_rom passes through every point; closed, the first is not repeated") {
        const std::vector <render_pos> through{{2, 2}, {12, 20}, {20, 4}, {30, 26}};
        const auto open = catmull_rom(through);
        for (const render_pos& p : through) {
            CHECK(contains(open, p));
        }
        CHECK(close_to(open.front(), through.front()));
        CHECK(close_to(open.back(), through.back()));
        const auto loop = catmull_rom(through, closed::yes);
        CHECK(loop.size() > open.size());
        CHECK_FALSE(close_to(loop.back(), loop.front()));
        CHECK(catmull_rom(std::vector <render_pos>{{4, 4}}) == std::vector <render_pos>{{4, 4}});
    }

    TEST_CASE("arc angles are degrees clockwise from +x on screen") {
        const render_pos centre{16, 16};
        const auto quarter = arc(centre, 10, 0, 90);
        CHECK(close_to(quarter.front(), render_pos{26, 16}));
        CHECK(close_to(quarter.back(), render_pos{16, 26}));     // +90: down the screen
        for (const render_pos& p : quarter) {
            CHECK(std::hypot(p.x - centre.x, p.y - centre.y) == doctest::Approx(10.0f).epsilon(1e-4));
        }
        const auto back = arc(centre, 10, 90, 0);
        CHECK(close_to(back.front(), render_pos{16, 26}));
        CHECK(close_to(back.back(), render_pos{26, 16}));
    }

    TEST_CASE("ellipse starts at its rightmost point, turns clockwise and is closed") {
        const auto e = ellipse(render_pos{16, 16}, 12, 6);
        REQUIRE(e.size() >= 4);
        CHECK(close_to(e.front(), render_pos{28, 16}));
        CHECK(e[1].y > e[0].y);                                // clockwise: down first
        CHECK_FALSE(close_to(e.back(), e.front()));
        // Too thin for its coordinates: its long axis.
        CHECK(ellipse(render_pos{100, 100}, 50, 1e-6f) == std::vector <render_pos>{{150, 100}, {50, 100}});
        CHECK(ellipse(render_pos{4, 4}, 0, 0) == std::vector <render_pos>{{4, 4}, {4, 4}});
    }

    TEST_CASE("curves check their input") {
        const render_pos ok{1, 1};
        const render_pos bad{not_a_number, 1};
        const render_pos endless{1, infinity};
        CHECK_THROWS_WITH((void) quadratic_bezier(bad, ok, ok), doctest::Contains("not finite"));
        CHECK_THROWS_WITH((void) cubic_bezier(ok, ok, endless, ok), doctest::Contains("not finite"));
        CHECK_THROWS_WITH((void) catmull_rom(std::vector <render_pos>{ok, bad}), doctest::Contains("not finite"));
        CHECK_THROWS_WITH((void) arc(bad, 1, 0, 90), doctest::Contains("not finite"));
        CHECK_THROWS_WITH((void) ellipse(endless, 1, 1), doctest::Contains("not finite"));
        for (const float tolerance : {0.0f, -1.0f, not_a_number, infinity}) {
            CAPTURE(tolerance);
            CHECK_THROWS_WITH((void) quadratic_bezier(ok, ok, ok, tolerance), doctest::Contains("tolerance"));
            CHECK_THROWS_WITH((void) cubic_bezier(ok, ok, ok, ok, tolerance), doctest::Contains("tolerance"));
            CHECK_THROWS_WITH((void) catmull_rom(std::vector <render_pos>{ok}, closed::no, tolerance),
                              doctest::Contains("tolerance"));
            CHECK_THROWS_WITH((void) arc(ok, 1, 0, 90, tolerance), doctest::Contains("tolerance"));
            CHECK_THROWS_WITH((void) ellipse(ok, 1, 1, tolerance), doctest::Contains("tolerance"));
        }
        for (const float radius : {-1.0f, not_a_number, infinity}) {
            CAPTURE(radius);
            CHECK_THROWS_WITH((void) arc(ok, radius, 0, 90), doctest::Contains("radius"));
            CHECK_THROWS_WITH((void) ellipse(ok, radius, 1), doctest::Contains("radius"));
            CHECK_THROWS_WITH((void) ellipse(ok, 1, radius), doctest::Contains("radius"));
        }
        for (const float angle : {not_a_number, infinity, -infinity}) {
            CAPTURE(angle);
            CHECK_THROWS_WITH((void) arc(ok, 1, angle, 90), doctest::Contains("angle"));
            CHECK_THROWS_WITH((void) arc(ok, 1, 0, angle), doctest::Contains("angle"));
        }
    }
}
