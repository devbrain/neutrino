//
// The ports' four line rules: RETRO's walk, u_vga's wrapped line, oldskewlish's Zingl line and
// David Dahl's line, and RETRO's line on its screen, against what the originals drew.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

#include <raster/lines.hh>

namespace {

using pixels = std::vector <std::pair <int, int>>;

/// The pixels of RETRO's walk from @p a to @p b on a screen of @p width by @p height.
pixels walk(neutrino::point a, neutrino::point b, int width, int height) {
    pixels found;
    for (const auto p : demoscene::walk_line_pixels(a, b, width, height)) {
        found.emplace_back(p.x(), p.y());
    }
    return found;
}

/// The pixels u_vga's line from @p a to @p b writes on a 320x200 screen, as (x, y), row by row.
pixels wrapped(neutrino::point a, neutrino::point b) {
    std::vector <std::uint8_t> screen(64000, 0);
    for (const std::uint16_t at : demoscene::wrapped_line_offsets(a, b)) {
        if (at < screen.size()) {
            screen[at] = 5;
        }
    }
    pixels found;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        if (screen[i] == 5) {
            found.emplace_back(static_cast <int>(i % 320), static_cast <int>(i / 320));
        }
    }
    return found;
}

/// The pixels of oldskewlish's line from @p a to @p b.
pixels bresenham(neutrino::point a, neutrino::point b) {
    pixels found;
    for (const auto p : demoscene::bresenham_line_pixels(a, b)) {
        found.emplace_back(p.x(), p.y());
    }
    return found;
}

/// The pixels of David Dahl's line from @p a to @p b.
pixels accumulator(neutrino::point a, neutrino::point b) {
    pixels found;
    for (const auto p : demoscene::accumulator_line_pixels(a, b)) {
        found.emplace_back(p.x(), p.y());
    }
    return found;
}

} // namespace

TEST_SUITE("demoscene::lib::lines") {
    TEST_CASE("RETRO's walk counts both ends in its lengths, its shorter axis stepping on the longer's") {
        CHECK(walk({0, 0}, {4, 2}, 320, 240) == pixels{{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}});
        CHECK(walk({2, 5}, {0, -4}, 8, 6) == pixels{{2, 5}, {2, 4}, {2, 3}, {2, 2}, {1, 1}, {1, 0}});
    }

    TEST_CASE("RETRO's walk takes no step off the screen along its longer axis, its error carried over") {
        CHECK(walk({-3, 0}, {4, 2}, 8, 6) == pixels{{0, 1}, {1, 1}, {2, 1}, {3, 2}, {4, 2}});
        CHECK(walk({-100000, 3}, {5, 3}, 8, 6) == pixels{{0, 3}, {1, 3}, {2, 3}, {3, 3}, {4, 3}, {5, 3}});
        CHECK(walk({10, 1}, {12, 1}, 8, 6).empty());
        // Where the error carried onto the screen moves the shorter axis's steps
        CHECK(walk({-5, 0}, {7, 5}, 8, 6) == pixels{{0, 2}, {1, 2}, {2, 3}, {3, 3}, {4, 4}, {5, 4}, {6, 5}, {7, 5}});
        CHECK(walk({3, -9}, {5, 4}, 8, 6) == pixels{{4, 0}, {5, 1}, {5, 2}, {5, 3}, {5, 4}});
    }

    TEST_CASE("u_vga's line steps as the unit does: a steep line one row past its end") {
        CHECK(wrapped({10, 10}, {12, 14}) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(wrapped({12, 14}, {10, 10}) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(wrapped({10, 10}, {14, 12}) == pixels{{10, 10}, {11, 10}, {12, 11}, {13, 12}, {14, 12}});
        CHECK(wrapped({14, 10}, {10, 12}) == pixels{{13, 10}, {14, 10}, {12, 11}, {10, 12}, {11, 12}});
        CHECK(wrapped({20, 30}, {16, 30}) == pixels{{16, 30}, {17, 30}, {18, 30}, {19, 30}, {20, 30}});
        CHECK(wrapped({7, 50}, {7, 47}) == pixels{{7, 47}, {7, 48}, {7, 49}, {7, 50}});
        CHECK(wrapped({318, 5}, {322, 5}) == pixels{{318, 5}, {319, 5}, {0, 6}, {1, 6}, {2, 6}});    // past the edge
        CHECK(wrapped({10, 199}, {10, 203}) == pixels{{10, 199}});                                  // past the end
    }

    TEST_CASE("u_vga's slanted lines give their first pixel twice, a steep one moving down first") {
        std::vector <std::uint16_t> shallow;
        for (const std::uint16_t at : demoscene::wrapped_line_offsets({1, 0}, {3, 1})) {
            shallow.push_back(at);
        }
        CHECK(shallow == std::vector <std::uint16_t>{1, 1, 2, 323});
        std::vector <std::uint16_t> steep;
        for (const std::uint16_t at : demoscene::wrapped_line_offsets({0, 0}, {1, 2})) {
            steep.push_back(at);
        }
        CHECK(steep == std::vector <std::uint16_t>{0, 320, 640, 961});     // (1, 3), a row past the end
    }

    TEST_CASE("oldskewlish's line is Zingl's, stepping either axis on a tie") {
        CHECK(bresenham({0, 0}, {4, 2}) == pixels{{0, 0}, {1, 1}, {2, 1}, {3, 2}, {4, 2}});
        CHECK(bresenham({0, 0}, {2, 4}) == pixels{{0, 0}, {1, 1}, {1, 2}, {2, 3}, {2, 4}});
        CHECK(bresenham({3, 3}, {0, 0}) == pixels{{3, 3}, {2, 2}, {1, 1}, {0, 0}});
        CHECK(bresenham({0, 0}, {5, 1}) == pixels{{0, 0}, {1, 0}, {2, 0}, {3, 1}, {4, 1}, {5, 1}});
        CHECK(bresenham({5, 5}, {5, 5}) == pixels{{5, 5}});
    }

    TEST_CASE("Dahl's line moves an axis where its sum passes the longer length, the shorter one late") {
        CHECK(accumulator({0, 0}, {4, 2}) == pixels{{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}});
        CHECK(accumulator({0, 0}, {5, 1}) == pixels{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 1}});
        CHECK(accumulator({0, 0}, {0, 3}) == pixels{{0, 0}, {0, 1}, {0, 2}, {0, 3}});
        CHECK(accumulator({3, 3}, {0, 0}) == pixels{{3, 3}, {2, 2}, {1, 1}, {0, 0}});
        CHECK(accumulator({2, 0}, {0, 5}) == pixels{{2, 0}, {2, 1}, {1, 2}, {1, 3}, {1, 4}, {0, 5}});
        CHECK(accumulator({5, 5}, {5, 5}) == pixels{{5, 5}});
    }

    TEST_CASE("RETRO's line on a screen of another size draws the library's pixels on it, and no others") {
        // lines off the right and the bottom of a 60x10 screen: what the 320x240 one gets there
        const std::array <std::array <int, 4>, 3> lines{{{55, 2, 64, 5}, {3, 8, 3, 14}, {-2, 0, 70, 9}}};
        std::vector <std::uint8_t> small(60 * 10, 0);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        std::uint8_t color = 1;
        for (const auto& [x1, y1, x2, y2] : lines) {
            demoscene::draw_line(small, x1, y1, x2, y2, color, 60, 10);
            demoscene::draw_line(screen, x1, y1, x2, y2, color);
            ++color;
        }
        int lit = 0;
        for (std::size_t y = 0; y < 10; ++y) {
            for (std::size_t x = 0; x < 60; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(small[y * 60 + x] == screen[y * 320 + x]);
                lit += small[y * 60 + x] != 0 ? 1 : 0;
            }
        }
        CHECK(lit > 20);
        CHECK_THROWS_AS(demoscene::draw_line(small, 0, 0, 1, 1, 1, 60, 11), std::invalid_argument);
        // the library's screen by default: 320x240
        std::vector <std::uint8_t> short_screen(320 * 239, 0);
        CHECK_THROWS_AS(demoscene::draw_line(short_screen, 0, 0, 10, 10, 1), std::invalid_argument);
        CHECK(std::all_of(short_screen.begin(), short_screen.end(), [](std::uint8_t v) { return v == 0; }));
        CHECK_NOTHROW(demoscene::draw_line(short_screen, 0, 0, 10, 10, 1, 320, 239));
    }
}
