//
// The effects' surfaces: a sphere shaded by its normals, Blinn-Phong lighting and a ball lit by it,
// a floor in perspective, a repeating map of heights filled by midpoint displacement, and the hash
// of a place.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <euler/coordinates/point2.hh>
#include <euler/vector/vector.hh>
#include <gallery/pixels.hh>
#include <gallery/surfaces.hh>
#include <neutrino/geometry_types.hh>

namespace {
    using vec3 = euler::vec3 <float>;

    constexpr std::uint8_t untouched = 99;

    // A grid of untouched pixels that shade_sphere() wrote: each pixel it shaded holds its visit's
    // number, from 1, and normals[number - 1] the normal it was shaded by
    struct shaded_sphere {
        int width;
        std::vector <std::uint8_t> pixels;
        std::vector <vec3> normals;

        [[nodiscard]] std::uint8_t at(int x, int y) const {
            return pixels[static_cast <std::size_t>(y * width + x)];
        }

        // The normal pixel (x, y) was shaded by, or nullptr when it was left untouched
        [[nodiscard]] const vec3* normal(int x, int y) const {
            const std::uint8_t number = at(x, y);
            return number == untouched ? nullptr : &normals[number - 1u];
        }
    };

    shaded_sphere shade(int width, int height, const neutrino::rect& area, euler::point2 <float> centre,
                        euler::vec2 <float> radii) {
        shaded_sphere s{width, std::vector <std::uint8_t>(static_cast <std::size_t>(width * height), untouched), {}};
        const demoscene::pixel_rows grid(s.pixels, width);
        demoscene::shade_sphere(grid, area, centre, radii, [&s](const vec3& n) {
            s.normals.push_back(n);
            return static_cast <std::uint8_t>(s.normals.size());
        });
        return s;
    }
}

TEST_SUITE("demoscene::lib::surfaces") {
    TEST_CASE("shade_sphere: the disc's pixels in reading order, the rim at length 1 inside") {
        const shaded_sphere s = shade(5, 5, {0, 0, 5, 5}, {2.0f, 2.0f}, {2.0f, 2.0f});
        // dx² + dy² ≤ 4 over the 5 by 5 square: the centre, 4 at distance 1, 4 diagonals, 4 at 2
        CHECK(s.normals.size() == 13);
        CHECK(s.at(2, 0) == 1);
        CHECK(s.at(2, 4) == 13);
        // The numbers run 1, 2, 3... through the shaded pixels in reading order
        std::uint8_t next = 1;
        for (int y = 0; y < 5; ++y) {
            for (int x = 0; x < 5; ++x) {
                if (s.at(x, y) != untouched) {
                    CHECK(s.at(x, y) == next);
                    ++next;
                }
            }
        }
        const vec3* centre = s.normal(2, 2);
        REQUIRE(centre != nullptr);
        CHECK((centre->x() == 0.0f && centre->y() == 0.0f && centre->z() == 1.0f));
        const vec3* rim = s.normal(4, 2);
        REQUIRE(rim != nullptr);
        CHECK((rim->x() == 1.0f && rim->y() == 0.0f && rim->z() == 0.0f));
        const vec3* up = s.normal(2, 0);
        REQUIRE(up != nullptr);
        CHECK((up->x() == 0.0f && up->y() == -1.0f));
        const vec3* diagonal = s.normal(3, 3);
        REQUIRE(diagonal != nullptr);
        CHECK((diagonal->x() == 0.5f && diagonal->y() == 0.5f && diagonal->z() == std::sqrt(0.5f)));
        CHECK(s.normal(4, 3) == nullptr);                     // 1 + 0.25 outside
    }

    TEST_CASE("shade_sphere: an ellipse divides each axis by its own radius") {
        const shaded_sphere wide = shade(9, 3, {0, 0, 9, 3}, {4.0f, 1.0f}, {4.0f, 1.0f});
        const vec3* rim = wide.normal(8, 1);
        REQUIRE(rim != nullptr);
        CHECK((rim->x() == 1.0f && rim->z() == 0.0f));
        const vec3* half = wide.normal(6, 1);
        REQUIRE(half != nullptr);
        CHECK((half->x() == 0.5f && half->y() == 0.0f));
        CHECK(wide.normal(4, 2) != nullptr);                  // dy / 1 = 1: on the rim
        CHECK(wide.normal(5, 2) == nullptr);
    }

    TEST_CASE("shade_sphere: only the area's pixels on the grid are shaded") {
        // A part of the disc: the area's pixels only
        const shaded_sphere part = shade(5, 5, {2, 2, 3, 1}, {2.0f, 2.0f}, {2.0f, 2.0f});
        CHECK(part.normals.size() == 3);
        CHECK(part.at(2, 2) == 1);
        CHECK(part.at(4, 2) == 3);
        CHECK(part.normal(2, 1) == nullptr);
        // A disc about the grid's corner, its area reaching past the grid: the quarter on the grid,
        // x² + y² ≤ 4 at (0, 0), (1, 0), (2, 0), (0, 1), (1, 1) and (0, 2)
        const shaded_sphere corner = shade(3, 3, {-2, -2, 5, 5}, {0.0f, 0.0f}, {2.0f, 2.0f});
        CHECK(corner.normals.size() == 6);
        CHECK(corner.at(0, 0) == 1);
        CHECK(corner.at(0, 2) == 6);
        CHECK(corner.normal(2, 1) == nullptr);
        CHECK(corner.normal(2, 2) == nullptr);
    }

    TEST_CASE("blinn_phong: ambient + diffuse + specular at n = L, the ambient alone at n ⟂ L or facing away") {
        const demoscene::blinn_phong_params lit{.light = {0.0f, 0.0f, 1.0f}, .ambient = 0.125f, .diffuse = 0.5f,
                                                .specular = 0.25f, .exponent = 8.0f};
        CHECK(demoscene::blinn_phong(vec3{0.0f, 0.0f, 1.0f}, lit) == 0.875f);
        CHECK(demoscene::blinn_phong(vec3{1.0f, 0.0f, 0.0f}, lit) == 0.125f);
        CHECK(demoscene::blinn_phong(vec3{0.0f, 0.0f, -1.0f}, lit) == 0.125f);
        // Kept within 0 to 1
        CHECK(demoscene::blinn_phong(vec3{0.0f, 0.0f, 1.0f}, {.ambient = 0.5f, .diffuse = 1.0f}) == 1.0f);
    }

    TEST_CASE("blinn_phong: the highlight is n·H / |H|, H halfway between the light and the viewer") {
        // L at 36.87° from the viewer: at n = L the highlight is cos(18.43°), 3 / sqrt(10)
        const vec3 light{0.6f, 0.0f, 0.8f};
        const float highlight = demoscene::blinn_phong(light, {.light = light, .diffuse = 0.0f, .specular = 1.0f});
        CHECK(highlight == doctest::Approx(3.0 / std::sqrt(10.0)).epsilon(1e-6));
        // At n = H itself the highlight is 1; the light is used as given, so a longer one lights more
        const float along_half = demoscene::blinn_phong(vec3{0.316227766f, 0.0f, 0.948683298f},
                                                        {.light = light, .diffuse = 0.0f, .specular = 1.0f});
        CHECK(along_half == doctest::Approx(1.0).epsilon(1e-6));
        CHECK(demoscene::blinn_phong(vec3{0.0f, 0.0f, 1.0f}, {.light = {0.0f, 0.0f, 0.5f}}) == 0.5f);
    }

    TEST_CASE("shade_ball: base + the light times entries inside the ellipse; nothing for a radius below 1") {
        std::vector <std::uint8_t> pixels(49, untouched);
        const demoscene::pixel_rows grid(pixels, 7);
        const demoscene::blinn_phong_params light{};
        demoscene::shade_ball(grid, {3, 3}, {0.5f, 2.0f}, light, 10, 100.0f);
        CHECK(std::ranges::count(pixels, untouched) == 49);
        demoscene::shade_ball(grid, {3, 3}, {2.0f, 2.0f}, light, 10, 100.0f);
        // The middle faces the light; the corners of the square about it are outside the ball
        CHECK(pixels[3 * 7 + 3] == 110);
        CHECK(pixels[1 * 7 + 1] == untouched);
        CHECK(pixels[0] == untouched);
        CHECK(pixels[3 * 7 + 2] > 10);
        CHECK(pixels[3 * 7 + 2] < 110);
    }

    TEST_CASE("coordinate_hash: x·73856093 xor y·19349663 over 32 bits, then mixed by shifts and a product") {
        static_assert(demoscene::coordinate_hash(0, 0) == 0);
        CHECK(demoscene::coordinate_hash(1, 0) == 0xb575b05bu);
        CHECK(demoscene::coordinate_hash(0, 1) == 0x349a633du);
        CHECK(demoscene::coordinate_hash(7, 3) == 0xdc240f8au);
        // A negative coordinate is its 32 bits
        CHECK(demoscene::coordinate_hash(-1, 0) == 0xecdf1dfau);
    }

    TEST_CASE("floor_uv: row y at depth / (y - horizon + 1), u and v from the vanishing column") {
        const demoscene::floor_point first = demoscene::floor_uv(160, 100, {});
        CHECK(first.depth == 160.0f);
        CHECK((first.uv.x() == 0.0f && first.uv.y() == 160.0f * 0.25f));
        const demoscene::floor_point p = demoscene::floor_uv(170, 103, {.depth = 40.0f, .scale = {0.5f, 0.25f}});
        CHECK(p.depth == 10.0f);                               // row 4 of the floor
        CHECK((p.uv.x() == 50.0f && p.uv.y() == 2.5f));       // 10 · 10 · 0.5, 10 · 0.25
        const demoscene::floor_point left = demoscene::floor_uv(150, 103, {.depth = 40.0f, .scale = {0.5f, 0.25f}});
        CHECK(left.uv.x() == -50.0f);
        const demoscene::floor_point moved = demoscene::floor_uv(10, 51, {.horizon = 50, .centre_x = 20});
        CHECK(moved.depth == 80.0f);
        CHECK(moved.uv.x() == -10.0f * 80.0f * 0.08f);
    }

    TEST_CASE("height_map: all 0 at first; at() repeats the square both ways") {
        demoscene::height_map map;
        CHECK(map.at(17, 200) == 0);
        map.at(3, 5) = 42;
        CHECK(map.at(3 + 256, 5 - 512) == 42);
        CHECK(map.at(-253, 261) == 42);
        CHECK(map.cells()[5 * 256 + 3] == 42);
        map.at(-1, -1) = 7;
        CHECK(map.at(255, 255) == 7);
    }

    TEST_CASE("height_map: nearest is the cell under the point, rounded down") {
        demoscene::height_map map;
        map.at(255, 3) = 9;
        map.at(0, 3) = 1;
        CHECK(map.nearest({-0.5f, 3.7f}) == 9);               // column -1, not 0
        CHECK(map.nearest({0.0f, 3.0f}) == 1);
        CHECK(map.nearest({255.99f, 3.5f}) == 9);
        CHECK(map.nearest({256.0f, 3.5f}) == 1);
    }

    TEST_CASE("height_map: bilinear midpoints and cells, across the square's edges") {
        demoscene::height_map map;
        map.at(0, 0) = 0;
        map.at(1, 0) = 100;
        map.at(0, 1) = 40;
        map.at(1, 1) = 200;
        CHECK(map.bilinear({0.0f, 0.0f}) == 0.0f);
        CHECK(map.bilinear({1.0f, 1.0f}) == 200.0f);
        CHECK(map.bilinear({0.5f, 0.0f}) == 50.0f);
        CHECK(map.bilinear({0.0f, 0.5f}) == 20.0f);
        CHECK(map.bilinear({0.5f, 0.5f}) == 85.0f);           // between 50 and 120
        CHECK(map.bilinear({256.5f, -255.5f}) == 85.0f);
        CHECK(map.bilinear({0.25f, 0.0f}) == 25.0f);
        // Column 255 and the next, column 0 again
        map.at(255, 0) = 80;
        CHECK(map.bilinear({255.5f, 0.0f}) == 40.0f);
        CHECK(map.bilinear({-0.5f, 0.0f}) == 40.0f);
    }

    TEST_CASE("fill_fractal: with no displacement every cell is the corner's height") {
        demoscene::height_map map;
        int calls = 0;
        demoscene::fill_fractal(map, 77, 70.0f, 0.53f, [&calls] {
            ++calls;
            return 0.5f;
        });
        CHECK(calls == 256 * 256 - 1);                         // a value for every cell but (0, 0)
        CHECK(std::all_of(map.cells().begin(), map.cells().end(), [](std::uint8_t h) { return h == 77; }));
    }

    TEST_CASE("fill_fractal: displaced by (random - 0.5) times the step's roughness, wrapping, truncated") {
        // Calls in order: the square's middle (128, 128), its edges' (128, 0) and (0, 128), then the
        // next step's first middle (64, 64)
        const auto fill = [](std::uint8_t corner, int raised) {
            demoscene::height_map map;
            int call = 0;
            demoscene::fill_fractal(map, corner, 70.0f, 0.53f, [&call, raised] {
                return call++ == raised ? 1.0f : 0.5f;
            });
            return map;
        };
        const demoscene::height_map first = fill(20, 0);
        CHECK(first.at(0, 0) == 20);
        CHECK(first.at(128, 128) == 55);                       // 20 + 0.5 * 70
        // The mean of (128, -128) = (128, 128), (128, 128), (0, 0) and (256, 0) = (0, 0): 37.5
        CHECK(first.at(128, 0) == 37);
        CHECK(first.at(0, 128) == 37);
        CHECK(fill(250, 0).at(128, 128) == 255);               // kept within 255
        CHECK(fill(20, 3).at(64, 64) == 38);                   // 20 + 0.5 * 70 * 0.53, truncated
        CHECK(fill(20, 3).at(128, 128) == 20);
    }

    TEST_CASE("fill_fractal: each mean reads its four cells round the square's edges, the same way round") {
        // Only the middle raised: a map mirrored in both axes and in the diagonal, as the means are
        demoscene::height_map map;
        int call = 0;
        demoscene::fill_fractal(map, 20, 70.0f, 0.53f, [&call] { return call++ == 0 ? 1.0f : 0.5f; });
        int asymmetric = 0;
        for (int y = 0; y < demoscene::height_map::size; ++y) {
            for (int x = 0; x < demoscene::height_map::size; ++x) {
                const std::uint8_t h = map.at(x, y);
                if (map.at(-x, y) != h || map.at(x, -y) != h || map.at(y, x) != h) {
                    ++asymmetric;
                }
            }
        }
        CHECK(asymmetric == 0);
        CHECK(map.at(64, 64) != map.at(64, 0));                // and not flat
    }
}
