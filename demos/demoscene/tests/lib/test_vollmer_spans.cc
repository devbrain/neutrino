//
// GRAPH.ASM's spans, by Daniel Vollmer: the edges that set each row's span, the pixels a span
// steps over, the depth buffer and the maps a pixel reads.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <geometry/vollmer_object.hh>
#include <raster/vollmer_spans.hh>

using namespace demoscene;

namespace {

constexpr int width = 320;

/// A corner where it shows, with its depth and its place in the environment.
vollmer_point corner(int x, int y, int z = 0, int environment_x = 0, int environment_y = 0) {
    vollmer_point p;
    p.x = static_cast <std::int16_t>(x);
    p.y = static_cast <std::int16_t>(y);
    p.z = static_cast <std::int16_t>(z);
    p.environment_x = static_cast <std::uint16_t>(environment_x);
    p.environment_y = static_cast <std::uint16_t>(environment_y);
    return p;
}

/// A page, its depth buffer cleared to 127, and maps: a texel's value the texture's row, and a
/// shade the environment's value, or the texel's with @p shade_texel.
struct pages {
    std::vector <std::uint8_t> page = std::vector <std::uint8_t>(64000, 0);
    std::vector <std::int8_t> depth = std::vector <std::int8_t>(64000, 127);
    std::vector <std::uint8_t> environment = std::vector <std::uint8_t>(65536);
    std::vector <std::uint8_t> texture = std::vector <std::uint8_t>(65536);
    std::vector <std::uint8_t> shades = std::vector <std::uint8_t>(65536);

    /// The environment's value: its column, or its row with @p by_row.
    explicit pages(bool by_row = false, bool shade_texel = false) {
        for (std::size_t i = 0; i < 65536; ++i) {
            environment[i] = static_cast <std::uint8_t>(by_row ? i >> 8 : i & 0xFF);
            texture[i] = static_cast <std::uint8_t>(i >> 8);
            shades[i] = static_cast <std::uint8_t>(shade_texel ? i >> 8 : i & 0xFF);
        }
    }

    [[nodiscard]] vollmer_maps maps() const { return {environment, texture, shades}; }
    [[nodiscard]] std::uint8_t at(int x, int y) const { return page[static_cast <std::size_t>(y * width + x)]; }
    [[nodiscard]] int lit() const {
        int n = 0;
        for (const std::uint8_t p : page) {
            n += p != 0 ? 1 : 0;
        }
        return n;
    }
};

} // namespace

TEST_SUITE("demoscene::lib::vollmer_spans") {
    TEST_CASE("an edge walked up the corners sets either end of its rows' spans, one walked down the start") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        spans.edge(corner(10, 10, 0, 256), corner(10, 12, 0, 256), 1, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.lit() == 0);
        spans.edge(corner(15, 12, 0, 256), corner(15, 10, 0, 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.lit() == 18);
        CHECK(p.at(10, 10) == 1);
        CHECK(p.at(15, 12) == 1);
        CHECK(p.at(16, 12) == 0);
    }

    TEST_CASE("a span's pixels step from its start, those left of the screen passed over") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        // 21 pixels, the environment's column 1 on a pixel
        spans.edge(corner(-10, 5), corner(-10, 6), 1, 4);
        spans.edge(corner(10, 6, 0, 21 * 256), corner(10, 5, 0, 21 * 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(0, 5) == 10);
        CHECK(p.at(10, 6) == 20);
        CHECK(p.lit() == 22);
    }

    TEST_CASE("a span past the right edge ends there, one from column 319 or to 0 is left out") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        spans.edge(corner(310, 5, 0, 256), corner(310, 5, 0, 256), 1, 4);
        spans.edge(corner(330, 5, 0, 256), corner(330, 4, 0, 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(310, 5) == 1);
        CHECK(p.at(319, 5) == 1);
        CHECK(p.lit() == 10);
        pages q;
        spans.begin_face();
        spans.edge(corner(319, 5, 0, 256), corner(330, 4, 0, 256), 2, 4);
        spans.edge(corner(-5, 8, 0, 256), corner(0, 7, 0, 256), 2, 4);
        spans.fill(q.page, q.depth, q.maps(), 0);
        CHECK(q.lit() == 0);
    }

    TEST_CASE("a span 32768 pixels wide or more is still drawn to the right edge, its pixels counted unsigned") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        // 35001 pixels from -30000, a count of -30535 in 16 bits
        spans.edge(corner(-30000, 5, 0, 256), corner(-30000, 5, 0, 256), 1, 4);
        spans.edge(corner(5000, 5, 0, 256), corner(5000, 4, 0, 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(0, 5) == 1);
        CHECK(p.at(319, 5) == 1);
        CHECK(p.lit() == 320);
    }

    TEST_CASE("the rows filled are those from the highest first end of an edge to the lowest") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        // two edges walked up from row 6 to row 3 set spans 10 to 20 on rows 3 to 6; their first
        // ends are on row 6 only
        spans.edge(corner(20, 6, 0, 256), corner(20, 3, 0, 256), 1, 4);
        spans.edge(corner(10, 6, 0, 256), corner(10, 3, 0, 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(10, 6) == 1);
        CHECK(p.at(20, 6) == 1);
        CHECK(p.at(10, 3) == 0);
        CHECK(p.at(15, 5) == 0);
        CHECK(p.lit() == 11);
    }

    TEST_CASE("an edge's rows above the screen are stepped over, those below it left out") {
        pages p(true);
        vollmer_spans spans;
        spans.begin_face();
        // 20 rows from -10, the environment's row 1 on a row
        spans.edge(corner(0, -10), corner(0, 9, 0, 0, 20 * 256), 1, 4);
        spans.edge(corner(5, 9, 0, 0, 20 * 256), corner(5, -10), 2, 4);
        spans.edge(corner(0, 195, 0, 0, 50 * 256), corner(0, 300, 0, 0, 50 * 256), 3, 4);
        spans.edge(corner(5, 300, 0, 0, 50 * 256), corner(5, 195, 0, 0, 50 * 256), 4, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(0, 0) == 10);
        CHECK(p.at(5, 9) == 19);
        CHECK(p.at(3, 10) == 0);
        CHECK(p.at(5, 199) == 50);
        CHECK(p.lit() == 10 * 6 + 5 * 6);
    }

    TEST_CASE("a pixel nearer than the depth buffer holds, by its depth's high byte, takes its shade") {
        pages p;
        p.depth[5 * width + 1] = 5;
        p.depth[5 * width + 2] = 4;
        p.depth[5 * width + 3] = 0;
        vollmer_spans spans;
        spans.begin_face();
        spans.edge(corner(1, 5, 5 * 256 - 1, 256), corner(1, 5, 5 * 256 - 1, 256), 1, 4);
        spans.edge(corner(3, 5, 5 * 256 - 1, 256), corner(3, 4, 5 * 256 - 1, 256), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 7);
        CHECK(p.at(1, 5) == 8);
        CHECK(p.at(2, 5) == 0);
        CHECK(p.at(3, 5) == 0);
        CHECK(p.depth[5 * width + 1] == 4);
        CHECK(p.depth[5 * width + 2] == 4);
        // high bytes over 127 are nearer than any
        pages q;
        q.depth[5 * width + 1] = -127;
        spans.begin_face();
        spans.edge(corner(1, 5, -256 * 128), corner(1, 5, -256 * 128), 1, 4);
        spans.edge(corner(2, 5, -256 * 128), corner(2, 4, -256 * 128), 2, 4);
        spans.fill(q.page, q.depth, q.maps(), 9);
        CHECK(q.at(1, 5) == 9);
        CHECK(q.depth[5 * width + 1] == -128);
    }

    TEST_CASE("the texture's corners go by the edge's number, a triangle's third edge back to its first") {
        for (const int corners : {3, 4}) {
            CAPTURE(corners);
            pages p(false, true);
            vollmer_spans spans;
            spans.begin_face();
            // walked from its top end, its second, (0, 32767) for a triangle and (0, 0) for a
            // square, toward its first, (32767, 0), half the way a row: at its first's row the
            // texture's row 64 or 0
            spans.edge(corner(5, 1), corner(5, 0), 3, corners);
            spans.fill(p.page, p.depth, p.maps(), 0);
            CHECK(p.at(5, 1) == (corners == 3 ? 64 : 0));
        }
        pages p(false, true);
        vollmer_spans spans;
        spans.begin_face();
        spans.edge(corner(5, 1), corner(5, 0), 1, 4);
        spans.fill(p.page, p.depth, p.maps(), 0);
        CHECK(p.at(5, 1) == 127);
        spans.begin_face();
        spans.edge(corner(6, 1), corner(6, 0), 2, 4);
        spans.fill(p.page, p.depth, p.maps(), 1);
        CHECK(p.at(6, 1) == 64);
        // there is no fifth
        spans.begin_face();
        spans.edge(corner(7, 1), corner(7, 0), 5, 5);
        spans.fill(p.page, p.depth, p.maps(), 1);
        CHECK(p.at(7, 1) == 0);
    }

    TEST_CASE("draw fills the faces turned toward the viewer, a fifth of 1 off it at most") {
        vollmer_object square;
        // wound as the objects' faces that face the viewer: its right edge walked up
        square.points = {corner(10, 10, 0, 256), corner(10, 20, 0, 256), corner(20, 20, 0, 256),
                         corner(20, 10, 0, 256)};
        square.faces.resize(1);
        square.faces[0].corners = 4;
        square.faces[0].corner = {0, 1, 2, 3};
        square.faces[0].turned_normal = {0, 0, 13106};
        pages p;
        vollmer_spans spans;
        spans.draw(square, p.page, p.depth, p.maps(), 0);
        CHECK(p.lit() == 11 * 11);
        CHECK(p.at(10, 10) == 1);
        CHECK(p.at(20, 20) == 1);
        square.faces[0].turned_normal.z = 13107;
        pages q;
        spans.draw(square, q.page, q.depth, q.maps(), 0);
        CHECK(q.lit() == 0);
    }

    TEST_CASE("a page or map too small, or an edge of 65536 rows, throws") {
        pages p;
        vollmer_spans spans;
        spans.begin_face();
        std::vector <std::uint8_t> small(63999);
        CHECK_THROWS_AS(spans.fill(small, p.depth, p.maps(), 0), std::invalid_argument);
        CHECK_THROWS_AS(spans.fill(p.page, p.depth, {p.environment, small, p.shades}, 0), std::invalid_argument);
        CHECK_THROWS_AS(spans.edge(corner(0, -32768), corner(0, 32767), 1, 4), std::domain_error);
    }
}
