//
// The own effects' loops over pixels: shaders, blocks, rows, columns, dots, lines, copies,
// checkerboards, stamps, mask stamps, triangle spans and clamped reads, on an effect's own
// picture and on a canvas's lock.
//
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include <gallery/pixels.hh>
#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>

using bytes = std::vector <std::uint8_t>;
using neutrino::render_pos;

namespace {
    template <typename T>
    constexpr bool takes_float_cells = requires(T u) { demoscene::checker(u, u, 8); }
                                       || requires(T u) { demoscene::checker(u, u, 8, 4); };

    int count_of(const bytes& pixels, std::uint8_t value) {
        int n = 0;
        for (const std::uint8_t p : pixels) {
            n += p == value ? 1 : 0;
        }
        return n;
    }
}

TEST_SUITE("demoscene::lib::pixels") {
    TEST_CASE("pixel_rows: whole rows of the width, packed; a width not above 0 or rows not whole refused") {
        bytes pixels(12, 0);
        const demoscene::pixel_rows rows(pixels, 4);
        CHECK(rows.width() == 4);
        CHECK(rows.height() == 3);
        rows.row(1)[2] = 7;
        CHECK(pixels[6] == 7);
        CHECK(rows.row(2).size() == 4);
        CHECK_THROWS_AS(demoscene::pixel_rows(pixels, 5), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::pixel_rows(pixels, 0), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::pixel_rows(pixels, -4), std::invalid_argument);
    }

    TEST_CASE("shade_pixels: every pixel in reading order, an area cut by the edges, nullopt keeps a pixel") {
        bytes pixels(12, 9);
        const demoscene::pixel_rows rows(pixels, 4);
        std::uint8_t next = 0;
        demoscene::shade_pixels(rows, [&next](int, int) { return next++; });
        CHECK(pixels == bytes{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});

        pixels.assign(12, 9);
        demoscene::shade_pixels(rows, neutrino::rect{-1, 1, 3, 5}, [](int x, int y) {
            return static_cast <std::uint8_t>(10 * y + x);
        });
        CHECK(pixels == bytes{9, 9, 9, 9, 10, 11, 9, 9, 20, 21, 9, 9});

        pixels.assign(12, 9);
        demoscene::shade_pixels(rows, [](int x, int y) -> std::optional <std::uint8_t> {
            if (x == y) {
                return std::nullopt;
            }
            return std::uint8_t{1};
        });
        CHECK(pixels == bytes{9, 1, 1, 1, 1, 9, 1, 1, 1, 1, 9, 1});

        pixels.assign(12, 9);
        demoscene::shade_pixels(rows, neutrino::rect{5, 0, 2, 2}, [](int, int) { return std::uint8_t{1}; });
        CHECK(count_of(pixels, 9) == 12);
    }

    TEST_CASE("shade_blocks: each block the colour of its top left pixel, the last ones cut; nullopt keeps a block") {
        bytes pixels(15, 0);
        const demoscene::pixel_rows rows(pixels, 5);
        demoscene::shade_blocks(rows, neutrino::dim{2, 2}, [](int x, int y) {
            return static_cast <std::uint8_t>(10 * y + x + 1);
        });
        CHECK(pixels == bytes{1, 1, 3, 3, 5,
                              1, 1, 3, 3, 5,
                              21, 21, 23, 23, 25});
        demoscene::shade_blocks(rows, neutrino::dim{3, 2}, [](int x, int y) {
            return static_cast <std::uint8_t>(10 * y + x + 1);
        });
        CHECK(pixels == bytes{1, 1, 1, 4, 4,
                              1, 1, 1, 4, 4,
                              21, 21, 21, 24, 24});
        demoscene::shade_blocks(rows, neutrino::dim{5, 3}, [](int, int) -> std::optional <std::uint8_t> {
            return std::nullopt;
        });
        CHECK(pixels[0] == 1);
        CHECK_THROWS_AS(demoscene::shade_blocks(rows, neutrino::dim{0, 2}, [](int, int) { return std::uint8_t{0}; }),
                        std::invalid_argument);
    }

    TEST_CASE("fill_rows: rows first_row to end_row - 1, whole, cut by the edges; a colour of the row, or one colour") {
        bytes pixels(12, 0);
        const demoscene::pixel_rows rows(pixels, 3);
        demoscene::fill_rows(rows, -2, 2, [](int y) { return static_cast <std::uint8_t>(y + 1); });
        CHECK(pixels == bytes{1, 1, 1, 2, 2, 2, 0, 0, 0, 0, 0, 0});
        demoscene::fill_rows(rows, 3, 9, 7);
        CHECK(pixels == bytes{1, 1, 1, 2, 2, 2, 0, 0, 0, 7, 7, 7});
        demoscene::fill_rows(rows, 2, 2, 5);
        CHECK(count_of(pixels, 5) == 0);
    }

    TEST_CASE("fill_column: rows first_row to end_row - 1 of the column, cut by the edges; none off the grid") {
        bytes pixels(12, 0);
        const demoscene::pixel_rows rows(pixels, 3);
        demoscene::fill_column(rows, 1, -2, 2, 7);
        CHECK(pixels == bytes{0, 7, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0});
        demoscene::fill_column(rows, 2, 3, 9, 5);
        CHECK(pixels == bytes{0, 7, 0, 0, 7, 0, 0, 0, 0, 0, 0, 5});
        demoscene::fill_column(rows, -1, 0, 4, 9);
        demoscene::fill_column(rows, 3, 0, 4, 9);
        demoscene::fill_column(rows, 0, 2, 2, 9);
        CHECK(count_of(pixels, 9) == 0);
    }

    TEST_CASE("plot_dot: the pixel on the grid, true; off it, nothing drawn and false") {
        bytes pixels(6, 0);
        const demoscene::pixel_rows rows(pixels, 3);
        CHECK(demoscene::plot_dot(rows, {2, 1}, 4));
        CHECK(demoscene::plot_dot(rows, {0, 0}, 3));
        CHECK(pixels == bytes{3, 0, 0, 0, 0, 4});
        CHECK_FALSE(demoscene::plot_dot(rows, {-1, 0}, 9));
        CHECK_FALSE(demoscene::plot_dot(rows, {3, 0}, 9));
        CHECK_FALSE(demoscene::plot_dot(rows, {0, -1}, 9));
        CHECK_FALSE(demoscene::plot_dot(rows, {0, 2}, 9));
        CHECK(count_of(pixels, 9) == 0);
    }

    TEST_CASE("for_each_line_pixel: both ends and the pixels between, each through write; off the grid left out") {
        bytes pixels(16, 1);
        const demoscene::pixel_rows rows(pixels, 4);
        const auto add_two = [](std::uint8_t p) { return static_cast <std::uint8_t>(p + 2); };
        demoscene::for_each_line_pixel(rows, {0, 0}, {3, 3}, add_two);
        CHECK(pixels == bytes{3, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 1, 1, 3});
        demoscene::for_each_line_pixel(rows, {-2, 1}, {5, 1}, add_two);
        CHECK(pixels == bytes{3, 1, 1, 1, 3, 5, 3, 3, 1, 1, 3, 1, 1, 1, 1, 3});
        demoscene::for_each_line_pixel(rows, {2, 2}, {2, 2}, add_two);
        CHECK(pixels[10] == 5);
    }

    TEST_CASE("sample_clamped: the entry at x, y; past an edge, the entry on the edge") {
        const bytes picture{1, 2, 3, 4, 5, 6};
        const neutrino::dim size{3, 2};
        CHECK(demoscene::sample_clamped(picture, size, 1, 1) == 5);
        CHECK(demoscene::sample_clamped(picture, size, -4, 0) == 1);
        CHECK(demoscene::sample_clamped(picture, size, 9, 0) == 3);
        CHECK(demoscene::sample_clamped(picture, size, 1, -1) == 2);
        CHECK(demoscene::sample_clamped(picture, size, 2, 7) == 6);
        CHECK(demoscene::sample_clamped(picture, size, -1, 5) == 4);
    }

    TEST_CASE("copy_rows onto a grid: whole rows from first_row down, as many as fit; a first_row below 0 refused") {
        bytes pixels(9, 0);
        const demoscene::pixel_rows rows(pixels, 3);
        const bytes picture{1, 2, 3, 4, 5, 6, 7, 8, 9};
        demoscene::copy_rows(rows, picture);
        CHECK(pixels == picture);
        const bytes band{9, 9, 9, 8, 8, 8};
        demoscene::copy_rows(rows, band, 1);
        CHECK(pixels == bytes{1, 2, 3, 9, 9, 9, 8, 8, 8});
        demoscene::copy_rows(rows, band, 2);
        CHECK(pixels == bytes{1, 2, 3, 9, 9, 9, 9, 9, 9});
        demoscene::copy_rows(rows, band, 3);
        const bytes ragged{5, 5, 5, 5};
        demoscene::copy_rows(rows, ragged);
        CHECK(pixels == bytes{5, 5, 5, 9, 9, 9, 9, 9, 9});
        CHECK_THROWS_AS(demoscene::copy_rows(rows, band, -1), std::invalid_argument);
        CHECK(pixels == bytes{5, 5, 5, 9, 9, 9, 9, 9, 9});
    }

    TEST_CASE("remap_indices on a grid: every pixel through the table; saturating_add stays within 0 to 255") {
        bytes pixels{0, 5, 200, 255, 10, 4};
        const demoscene::pixel_rows rows(pixels, 3);
        demoscene::remap_indices(rows, demoscene::decay_table(4));
        CHECK(pixels == bytes{0, 1, 196, 251, 6, 0});
        static_assert(demoscene::saturating_add(250, 3) == 253);
        static_assert(demoscene::saturating_add(250, 10) == 255);
        static_assert(demoscene::saturating_add(3, -10) == 0);
        static_assert(demoscene::saturating_add(0, 0) == 0);
    }

    TEST_CASE("checker: odd cells of a board whose cell at 0, 0 is even, on both sides of 0") {
        CHECK_FALSE(demoscene::checker(0, 0));
        CHECK(demoscene::checker(1, 0));
        CHECK_FALSE(demoscene::checker(1, 1));
        CHECK(demoscene::checker(-1, 0));
        CHECK_FALSE(demoscene::checker(15, 15, 16));
        CHECK(demoscene::checker(16, 15, 16));
        CHECK(demoscene::checker(-1, 0, 16));
        CHECK(demoscene::checker(-16, 0, 16));
        CHECK_FALSE(demoscene::checker(-17, 0, 16));
        CHECK_FALSE(demoscene::checker(31, 24, 32, 25));
        CHECK(demoscene::checker(31, 25, 32, 25));
        CHECK(demoscene::checker(32, 24, 32, 25));
        static_assert(demoscene::checker(20, 0, 20));
        CHECK_THROWS_AS(static_cast <void>(demoscene::checker(1, 1, 0)), std::invalid_argument);
        CHECK_THROWS_AS(static_cast <void>(demoscene::checker(1, 1, 4, -2)), std::invalid_argument);
        static_assert(!takes_float_cells <float>);
        static_assert(!takes_float_cells <double>);
        CHECK_FALSE(demoscene::checker(0.5f, 0.5f));
        CHECK(demoscene::checker(-0.5f, 0.5f));
        CHECK(demoscene::checker(1.0f, 0.0f));
        CHECK_FALSE(demoscene::checker(-1.0f, -0.25f));
    }

    TEST_CASE("stamp: the weights above 0 written round the anchor, cut by the edges; a bad footprint refused") {
        bytes pixels(16, 10);
        const demoscene::pixel_rows rows(pixels, 4);
        constexpr std::array <std::uint8_t, 9> plus{0, 1, 0, 1, 2, 1, 0, 1, 0};
        const demoscene::footprint shape{3, 3, {1, 1}, plus};
        const auto add = [](std::uint8_t pixel, std::uint8_t weight) {
            return static_cast <std::uint8_t>(pixel + weight);
        };
        demoscene::stamp(rows, {1, 1}, shape, add);
        CHECK(pixels == bytes{10, 11, 10, 10,
                              11, 12, 11, 10,
                              10, 11, 10, 10,
                              10, 10, 10, 10});
        pixels.assign(16, 10);
        demoscene::stamp(rows, {3, 3}, shape, add);
        CHECK(pixels == bytes{10, 10, 10, 10,
                              10, 10, 10, 10,
                              10, 10, 10, 11,
                              10, 10, 11, 12});
        pixels.assign(16, 10);
        demoscene::stamp(rows, {-2, 1}, shape, add);
        demoscene::stamp(rows, {1, 6}, shape, add);
        CHECK(count_of(pixels, 10) == 16);
        const demoscene::footprint corner{2, 2, {0, 0}, plus};
        CHECK_THROWS_AS(demoscene::stamp(rows, {0, 0}, corner, add), std::invalid_argument);
        CHECK(count_of(pixels, 10) == 16);
    }

    TEST_CASE("stamp_mask: the set pixels, each a scale by scale block in its row's colour, cut by the edges; "
              "a scale not above 0 refused") {
        // An L: the left column and the bottom row of a 2 by 3 mask
        neutrino::bitmask ell(2, 3);
        ell.set(0, 0, true);
        ell.set(0, 1, true);
        ell.set(0, 2, true);
        ell.set(1, 2, true);
        bytes pixels(20, 0);
        const demoscene::pixel_rows rows(pixels, 5);
        demoscene::stamp_mask(rows, {1, 0}, ell, std::uint8_t{7});
        CHECK(pixels == bytes{0, 7, 0, 0, 0,
                              0, 7, 0, 0, 0,
                              0, 7, 7, 0, 0,
                              0, 0, 0, 0, 0});
        // Each pixel 2 by 2, whole on the grid, each mask row its own colour
        pixels.assign(20, 0);
        demoscene::stamp_mask(rows, {0, 0}, ell, [](int row) { return static_cast <std::uint8_t>(1 + row); }, 2);
        CHECK(pixels == bytes{1, 1, 0, 0, 0,
                              1, 1, 0, 0, 0,
                              2, 2, 0, 0, 0,
                              2, 2, 0, 0, 0});
        // Over the left edge: a block's right column stays
        pixels.assign(20, 0);
        demoscene::stamp_mask(rows, {-1, 0}, ell, std::uint8_t{5}, 2);
        CHECK(pixels == bytes{5, 0, 0, 0, 0,
                              5, 0, 0, 0, 0,
                              5, 0, 0, 0, 0,
                              5, 0, 0, 0, 0});
        // The right and bottom edges cutting the blocks
        pixels.assign(20, 0);
        demoscene::stamp_mask(rows, {4, 0}, ell, [](int row) { return static_cast <std::uint8_t>(1 + row); }, 2);
        CHECK(pixels == bytes{0, 0, 0, 0, 1,
                              0, 0, 0, 0, 1,
                              0, 0, 0, 0, 2,
                              0, 0, 0, 0, 2});
        // Above and left of the grid: only the pixels on it
        pixels.assign(20, 0);
        demoscene::stamp_mask(rows, {-1, -2}, ell, std::uint8_t{9});
        CHECK(pixels == bytes{9, 0, 0, 0, 0,
                              0, 0, 0, 0, 0,
                              0, 0, 0, 0, 0,
                              0, 0, 0, 0, 0});
        pixels.assign(20, 0);
        demoscene::stamp_mask(rows, {5, 0}, ell, std::uint8_t{9});
        demoscene::stamp_mask(rows, {0, 4}, ell, std::uint8_t{9});
        demoscene::stamp_mask(rows, {0, 0}, neutrino::bitmask{}, std::uint8_t{9});
        CHECK(count_of(pixels, 0) == 20);
        // Below a grid that is the first rows of a larger picture: the rows after it untouched
        bytes picture(25, 0);
        const demoscene::pixel_rows top_rows(std::span <std::uint8_t>(picture).first(20), 5);
        demoscene::stamp_mask(top_rows, {0, 3}, ell, std::uint8_t{9}, 2);
        CHECK(picture == bytes{0, 0, 0, 0, 0,
                               0, 0, 0, 0, 0,
                               0, 0, 0, 0, 0,
                               9, 9, 0, 0, 0,
                               0, 0, 0, 0, 0});
        CHECK_THROWS_AS(demoscene::stamp_mask(rows, {0, 0}, ell, std::uint8_t{9}, 0), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::stamp_mask(rows, {0, 0}, ell, std::uint8_t{9}, -1), std::invalid_argument);
        CHECK(count_of(pixels, 0) == 20);
    }

    TEST_CASE("for_each_triangle_span: a square's halves fill it once; cut by the clip; flat or not finite, none") {
        bytes pixels(36, 0);
        const demoscene::pixel_rows rows(pixels, 6);
        const neutrino::rect all{0, 0, 6, 6};
        const auto add_one = [&rows](int y, int x_begin, int x_end) {
            for (int x = x_begin; x < x_end; ++x) {
                ++rows.row(y)[static_cast <std::size_t>(x)];
            }
        };
        demoscene::for_each_triangle_span(render_pos{1, 1}, render_pos{5, 1}, render_pos{5, 5}, all, add_one);
        demoscene::for_each_triangle_span(render_pos{1, 1}, render_pos{5, 5}, render_pos{1, 5}, all, add_one);
        CHECK(count_of(pixels, 1) == 16);
        CHECK(count_of(pixels, 2) == 0);
        CHECK(rows.row(1)[1] == 1);
        CHECK(rows.row(4)[4] == 1);
        CHECK(rows.row(5)[5] == 0);

        pixels.assign(36, 0);
        demoscene::for_each_triangle_span(render_pos{-4, -4}, render_pos{20, -4}, render_pos{-4, 20},
                                          neutrino::rect{1, 1, 3, 3}, add_one);
        CHECK(count_of(pixels, 1) == 9);
        CHECK(rows.row(1)[1] == 1);
        CHECK(rows.row(0)[0] == 0);
        CHECK(rows.row(4)[4] == 0);

        pixels.assign(36, 0);
        demoscene::for_each_triangle_span(render_pos{0, 0}, render_pos{2, 2}, render_pos{4, 4}, all, add_one);
        demoscene::for_each_triangle_span(render_pos{0, 3}, render_pos{6, 3}, render_pos{3, 3}, all, add_one);
        demoscene::for_each_triangle_span(render_pos{0, 0}, render_pos{4, 0}, render_pos{std::nanf(""), 4}, all,
                                          add_one);
        CHECK(count_of(pixels, 0) == 36);
    }

    TEST_CASE("for_each_triangle_span covers the pixels the canvas's fill_polygon fills") {
        neutrino::indexed_canvas canvas = neutrino::indexed_canvas::create(neutrino::dim{48, 40});
        const neutrino::rect all{0, 0, 48, 40};
        const std::array <std::array <render_pos, 3>, 5> triangles{{
            {{{3.0f, 2.0f}, {40.0f, 9.0f}, {11.0f, 37.0f}}},
            {{{0.5f, 0.5f}, {20.5f, 0.5f}, {0.5f, 20.5f}}},
            {{{47.3f, 1.7f}, {2.2f, 18.6f}, {30.9f, 39.1f}}},
            {{{-10.0f, 5.0f}, {60.0f, 12.5f}, {24.0f, 50.0f}}},
            {{{12.25f, 30.75f}, {12.25f, 3.5f}, {35.0f, 17.125f}}},
        }};
        for (const auto& t : triangles) {
            canvas.clear();
            canvas.fill_polygon(t, 1);
            bytes spans(48 * 40, 0);
            const demoscene::pixel_rows rows(spans, 48);
            demoscene::for_each_triangle_span(t[0], t[1], t[2], all, [&rows](int y, int x_begin, int x_end) {
                for (int x = x_begin; x < x_end; ++x) {
                    rows.row(y)[static_cast <std::size_t>(x)] = 1;
                }
            });
            int differing = 0;
            for (int y = 0; y < 40; ++y) {
                for (int x = 0; x < 48; ++x) {
                    differing += canvas.get_index(x, y) != rows.row(y)[static_cast <std::size_t>(x)] ? 1 : 0;
                }
            }
            CHECK(differing == 0);
        }
    }

    TEST_CASE("for_each_triangle_span on a canvas's lock, and triangle_plane: the corners' values, even between") {
        neutrino::indexed_canvas canvas = neutrino::indexed_canvas::create(neutrino::dim{8, 8});
        canvas.clear();
        const render_pos a{0, 0};
        const render_pos b{8, 0};
        const render_pos c{0, 8};
        const demoscene::triangle_plane u(a, b, c, 0.0f, 80.0f, 0.0f);
        {
            const auto lock = canvas.lock();
            demoscene::for_each_triangle_span(a, b, c, neutrino::rect{0, 0, 8, 8}, [&](int y, int x_begin, int x_end) {
                for (int x = x_begin; x < x_end; ++x) {
                    const float value = u.at(static_cast <float>(x) + 0.5f, static_cast <float>(y) + 0.5f);
                    lock.row(y)[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(value);
                }
            });
        }
        CHECK(canvas.get_index(0, 0) == 5);
        CHECK(canvas.get_index(3, 2) == 35);
        CHECK(canvas.get_index(7, 7) == 0);
        CHECK(u.at(8.0f, 0.0f) == doctest::Approx(80.0f));
        CHECK(u.at(0.0f, 8.0f) == doctest::Approx(0.0f));
        const demoscene::triangle_plane v(a, b, c, 1.0f, 2.0f, 5.0f);
        CHECK(v.at(0.0f, 8.0f) == doctest::Approx(5.0f));
        CHECK(v.at(4.0f, 4.0f) == doctest::Approx(3.5f));
        const demoscene::triangle_plane flat(a, render_pos{4, 4}, render_pos{8, 8}, 3.0f, 9.0f, 1.0f);
        CHECK(flat.at(6.0f, 1.0f) == doctest::Approx(3.0f));
    }
}
