#include <doctest/doctest.h>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
    using namespace neutrino;

    // A mask as rows of '#' (solid) and '.' (transparent).
    std::vector <std::string> picture_of(const bitmask& m) {
        std::vector <std::string> rows;
        for (int y = 0; y < m.height(); ++y) {
            std::string row;
            for (int x = 0; x < m.width(); ++x) {
                row += m.get(x, y) ? '#' : '.';
            }
            rows.push_back(row);
        }
        return rows;
    }

    // An image of @p format whose row y is @p rows[y], as stored.
    image raw_image(pixel_format format, int width, std::initializer_list <std::vector <std::uint8_t>> rows) {
        auto img = image::create_rgb(width, static_cast <int>(rows.size()), format);
        REQUIRE(img.has_value());
        const auto bytes = img->pixels();
        std::size_t y = 0;
        for (const auto& row : rows) {
            REQUIRE(row.size() <= img->pitch());
            std::copy(row.begin(), row.end(), bytes.begin() + static_cast <std::ptrdiff_t>(y * img->pitch()));
            ++y;
        }
        return std::move(*img);
    }

    // Palette entries 1 and 2 share one colour; 0 and 3 have their own.
    palette shared_colour_palette() {
        return load_palette(std::vector <std::uint8_t>{0, 0, 0, 200, 10, 10, 200, 10, 10, 0, 90, 0},
                            palette_encoding::rgb8);
    }
}

TEST_SUITE("neutrino::video::atlas::bitmask") {
    TEST_CASE("Constructor and dimensions") {
        neutrino::bitmask empty_mask;
        CHECK(empty_mask.width() == 0);
        CHECK(empty_mask.height() == 0);

        neutrino::bitmask mask(8, 12);
        CHECK(mask.width() == 8);
        CHECK(mask.height() == 12);

        // All bits should be initialized to false
        for (int y = 0; y < 12; ++y) {
            for (int x = 0; x < 8; ++x) {
                CHECK_FALSE(mask.get(x, y));
            }
        }
    }

    TEST_CASE("Get and Set values inside and outside bounds") {
        neutrino::bitmask mask(4, 4);

        mask.set(1, 2, true);
        CHECK(mask.get(1, 2));

        mask.set(1, 2, false);
        CHECK_FALSE(mask.get(1, 2));

        // Corner boundaries
        mask.set(0, 0, true);
        mask.set(3, 3, true);
        CHECK(mask.get(0, 0));
        CHECK(mask.get(3, 3));

        // Negative boundaries (no-op sets, should safely return false)
        mask.set(-1, 0, true);
        mask.set(0, -1, true);
        CHECK_FALSE(mask.get(-1, 0));
        CHECK_FALSE(mask.get(0, -1));

        // Positive out-of-bounds (no-op sets, should safely return false)
        mask.set(4, 0, true);
        mask.set(0, 4, true);
        mask.set(4, 4, true);
        CHECK_FALSE(mask.get(4, 0));
        CHECK_FALSE(mask.get(0, 4));
        CHECK_FALSE(mask.get(4, 4));
    }

    TEST_CASE("Constructor rejects invalid dimensions") {
        CHECK_THROWS(neutrino::bitmask(-1, 5));
        CHECK_THROWS(neutrino::bitmask(5, -1));
        CHECK_THROWS(neutrino::bitmask(65536, 65536));
        CHECK_THROWS(neutrino::bitmask(std::numeric_limits <int>::max(), 2));
    }

    TEST_CASE("Overlaps: No-overlap scenarios (Empty, Transparent, Disjoint)") {
        neutrino::bitmask emptyA;
        neutrino::bitmask emptyB;
        CHECK_FALSE(emptyA.overlaps(emptyB, 0, 0));

        neutrino::bitmask maskA(4, 4);
        neutrino::bitmask maskB(4, 4);
        // Completely transparent masks with valid dimensions should not overlap
        CHECK_FALSE(maskA.overlaps(maskB, 0, 0));

        // Populated masks with disjoint bounds (extremely far translations)
        maskA.set(0, 0, true);
        maskB.set(0, 0, true);
        CHECK_FALSE(maskA.overlaps(maskB, 100, 100));
        CHECK_FALSE(maskA.overlaps(maskB, -100, -100));
        CHECK_FALSE(maskA.overlaps(maskB, 4, 0));  // Exactly touching on right side
        CHECK_FALSE(maskA.overlaps(maskB, -4, 0)); // Exactly touching on left side
        CHECK_FALSE(maskA.overlaps(maskB, 0, 4));  // Exactly touching on bottom side
        CHECK_FALSE(maskA.overlaps(maskB, 0, -4)); // Exactly touching on top side
    }

    TEST_CASE("Overlaps: Relative Quadrant Offset Translations") {
        // We test all 4 quadrants of translations to make sure
        // loops work correctly with relative dx and dy offsets.
        neutrino::bitmask mask1(3, 3);
        neutrino::bitmask mask2(3, 3);

        mask1.set(1, 1, true); // Solid pixel in the center
        mask2.set(1, 1, true); // Solid pixel in the center

        // 1. Center / No Offset (dx = 0, dy = 0)
        CHECK(mask1.overlaps(mask2, 0, 0));

        // 2. Shift Top-Left (dx < 0, dy < 0)
        // Shifting mask2 top-left means its center shifts to (0,0) in mask1's space
        CHECK_FALSE(mask1.overlaps(mask2, -1, -1));
        mask1.set(0, 0, true);
        CHECK(mask1.overlaps(mask2, -1, -1));

        // 3. Shift Top-Right (dx > 0, dy < 0)
        // Shifting mask2 top-right means its center shifts to (2,0) in mask1's space
        CHECK_FALSE(mask1.overlaps(mask2, 1, -1));
        mask1.set(2, 0, true);
        CHECK(mask1.overlaps(mask2, 1, -1));

        // 4. Shift Bottom-Left (dx < 0, dy > 0)
        // Shifting mask2 bottom-left means its center shifts to (0,2) in mask1's space
        CHECK_FALSE(mask1.overlaps(mask2, -1, 1));
        mask1.set(0, 2, true);
        CHECK(mask1.overlaps(mask2, -1, 1));

        // 5. Shift Bottom-Right (dx > 0, dy > 0)
        // Shifting mask2 bottom-right means its center shifts to (2,2) in mask1's space
        CHECK_FALSE(mask1.overlaps(mask2, 1, 1));
        mask1.set(2, 2, true);
        CHECK(mask1.overlaps(mask2, 1, 1));
    }

    TEST_CASE("Overlaps: Solid vs Transparent Boundary Intersections") {
        neutrino::bitmask mask1(2, 2);
        neutrino::bitmask mask2(2, 2);

        // Solid diagonal in mask1
        mask1.set(0, 0, true);
        mask1.set(1, 1, true);

        // Solid diagonal in mask2
        mask2.set(0, 1, true);
        mask2.set(1, 0, true);

        // With offset (0,0), their diagonals cross but do they overlap?
        // Digonals cross at the sub-pixel boundary, but at integer level:
        // mask1: (0,0)=true, (0,1)=false, (1,0)=false, (1,1)=true
        // mask2: (0,0)=false, (0,1)=true, (1,0)=true, (1,1)=false
        // They should NOT overlap since no cell has true in both masks.
        CHECK_FALSE(mask1.overlaps(mask2, 0, 0));

        // Shifting mask2 by dx = 1 makes:
        // mask2 shifted: (1,1)=true (mapped from (0,1)), (1,0)=false
        // Now it overlaps with mask1's (1,1)
        CHECK(mask1.overlaps(mask2, 1, 0));
    }

    TEST_CASE("Overlaps: Self Collision") {
        neutrino::bitmask mask(4, 4);
        CHECK_FALSE(mask.overlaps(mask, 0, 0)); // Transparent self collision

        mask.set(2, 2, true);
        CHECK(mask.overlaps(mask, 0, 0)); // Solid self collision

        // Shifts that keep the pixel inside its own boundary
        CHECK_FALSE(mask.overlaps(mask, 1, 1));
        mask.set(3, 3, true);
        CHECK(mask.overlaps(mask, 1, 1)); // (2,2) shifted by (1,1) hits (3,3)
    }

    TEST_CASE("Overlaps: Multi-pixel scanning / Large masks") {
        // Two 64x64 masks that meet only at mask1's last pixel
        neutrino::bitmask mask1(64, 64);
        neutrino::bitmask mask2(64, 64);

        // Set one pixel at the very end of row
        mask1.set(63, 63, true);
        mask2.set(0, 0, true);

        // Offsets needed to make them collide
        CHECK_FALSE(mask1.overlaps(mask2, 0, 0));
        CHECK(mask1.overlaps(mask2, 63, 63));
    }

    TEST_CASE("row gives one byte per pixel; a row outside the mask throws") {
        neutrino::bitmask mask(5, 2);
        mask.set(1, 1, true);
        mask.set(4, 1, true);
        const auto row = mask.row(1);
        REQUIRE(row.size() == 5);
        CHECK(row[0] == 0);
        CHECK(row[1] != 0);
        CHECK(row[4] != 0);
        CHECK(mask.row(0)[1] == 0);
        CHECK_THROWS_AS((void)mask.row(2), std::runtime_error);
        CHECK_THROWS_AS((void)mask.row(-1), std::runtime_error);
    }
}

TEST_SUITE("neutrino::video make_bitmask") {
    TEST_CASE("an RGBA image: alpha 0 is transparent, any other alpha solid; the area's top-left is (0, 0)") {
        auto b = rgba_image_builder({4, 3});
        b.set(1, 0, color{9, 9, 9, 1});
        b.set(3, 1, color{9, 9, 9, 255});
        b.set(0, 2, color{0, 0, 0, 128});
        b.set(2, 2, color{255, 255, 255, 255});
        const image img = std::move(b).build();
        CHECK(picture_of(make_bitmask(img, rect{0, 0, 4, 3}))
              == std::vector <std::string>{".#..", "...#", "#.#."});
        CHECK(picture_of(make_bitmask(img, rect{1, 1, 3, 2})) == std::vector <std::string>{"..#", ".#."});
        CHECK(picture_of(make_bitmask(img, rect{3, 1, 1, 1})) == std::vector <std::string>{"#"});
    }

    TEST_CASE("an RGBA image's colour key is its colour at any alpha, as a draw leaves it out") {
        auto b = rgba_image_builder({4, 1});
        b.set(0, 0, color{10, 20, 30, 105}); // the key
        b.set(1, 0, color{10, 20, 30, 255}); // the key's colour, other alpha
        b.set(2, 0, color{10, 20, 31, 105}); // other colour, the key's alpha
        image img = std::move(b).build();     // (3, 0) stays alpha 0
        REQUIRE(img.set_color_key(color{10, 20, 30, 105}).has_value());
        CHECK(picture_of(make_bitmask(img, rect{0, 0, 4, 1})) == std::vector <std::string>{"..#."});
    }

    TEST_CASE("an image without alpha is solid but for its colour key") {
        auto created = image::create_rgb(3, 2, pixel_format::RGB24);
        REQUIRE(created.has_value());
        image img = std::move(*created);
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 3; ++x) {
                REQUIRE(img.put_pixel(x, y, (x + y) % 2 == 0 ? color{255, 0, 255, 255} : color{1, 2, 3, 255}));
            }
        }
        CHECK(picture_of(make_bitmask(img, rect{0, 0, 3, 2})) == std::vector <std::string>{"###", "###"});
        REQUIRE(img.set_color_key(color{255, 0, 255, 255}).has_value());
        CHECK(picture_of(make_bitmask(img, rect{0, 0, 3, 2})) == std::vector <std::string>{".#.", "#.#"});
    }

    TEST_CASE("an indexed image is masked by index: only the key's index, not its colour, is transparent") {
        auto b = indexed_image_builder({4, 2}, shared_colour_palette(), 2);
        b.set(0, 0, 1); // the key's colour, another index
        b.set(1, 0, 2);
        b.set(2, 0, 3);
        b.set(3, 1, 2);
        const image img = std::move(b).build(); // the rest stays index 0
        CHECK(picture_of(make_bitmask(img, rect{0, 0, 4, 2})) == std::vector <std::string>{"#.##", "###."});
        CHECK(picture_of(make_bitmask(img, rect{1, 0, 2, 2})) == std::vector <std::string>{".#", "##"});
    }

    TEST_CASE("an indexed image without a palette is masked by its key; without a key it is solid") {
        auto keyed = indexed_image_builder({3, 1}, 7);
        keyed.set(1, 0, 7);
        CHECK(picture_of(make_bitmask(std::move(keyed).build(), rect{0, 0, 3, 1}))
              == std::vector <std::string>{"#.#"});

        auto plain = indexed_image_builder({3, 1}, shared_colour_palette());
        plain.set(1, 0, 2);
        CHECK(picture_of(make_bitmask(std::move(plain).build(), rect{0, 0, 3, 1}))
              == std::vector <std::string>{"###"});
    }

    TEST_CASE("the small indexed formats are read by index, in their own bit order") {
        SUBCASE("INDEX4MSB: a byte's first pixel is its high half") {
            image img = raw_image(pixel_format::INDEX4MSB, 3, {{0x12, 0x30}, {0x21, 0x20}});
            REQUIRE(img.set_color_key(2U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 3, 2})) == std::vector <std::string>{"#.#", ".#."});
            CHECK(picture_of(make_bitmask(img, rect{1, 1, 2, 1})) == std::vector <std::string>{"#."});
        }
        SUBCASE("INDEX4LSB: a byte's first pixel is its low half") {
            image img = raw_image(pixel_format::INDEX4LSB, 3, {{0x12, 0x03}});
            REQUIRE(img.set_color_key(2U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 3, 1})) == std::vector <std::string>{".##"});
        }
        SUBCASE("INDEX2MSB: a byte's first pixel is its two high bits") {
            // Indices 1, 2, 3, 0 and 2.
            image img = raw_image(pixel_format::INDEX2MSB, 5, {{0b01101100, 0b10000000}});
            REQUIRE(img.set_color_key(0U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 5, 1})) == std::vector <std::string>{"###.#"});
            CHECK(picture_of(make_bitmask(img, rect{3, 0, 2, 1})) == std::vector <std::string>{".#"});
        }
        SUBCASE("INDEX2LSB: a byte's first pixel is its two low bits") {
            // Indices 1, 2, 3, 0 and 2.
            image img = raw_image(pixel_format::INDEX2LSB, 5, {{0b00111001, 0b00000010}});
            REQUIRE(img.set_color_key(2U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 5, 1})) == std::vector <std::string>{"#.##."});
            CHECK(picture_of(make_bitmask(img, rect{2, 0, 3, 1})) == std::vector <std::string>{"##."});
        }
        SUBCASE("INDEX1MSB, across a byte") {
            image img = raw_image(pixel_format::INDEX1MSB, 10, {{0b10110000, 0b01000000}});
            REQUIRE(img.set_color_key(0U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 10, 1})) == std::vector <std::string>{"#.##.....#"});
            CHECK(picture_of(make_bitmask(img, rect{7, 0, 3, 1})) == std::vector <std::string>{"..#"});
        }
        SUBCASE("INDEX1LSB, across a byte") {
            image img = raw_image(pixel_format::INDEX1LSB, 10, {{0b00001101, 0b00000010}});
            REQUIRE(img.set_color_key(0U).has_value());
            CHECK(picture_of(make_bitmask(img, rect{0, 0, 10, 1})) == std::vector <std::string>{"#.##.....#"});
        }
    }

    TEST_CASE("an area that is empty or not inside the image, and an empty image, throw") {
        const image img = std::move(rgba_image_builder({4, 3})).build();
        CHECK_THROWS_WITH((void) make_bitmask(img, rect{0, 0, 0, 3}), doctest::Contains("the area is empty"));
        CHECK_THROWS_WITH((void) make_bitmask(img, rect{0, 0, 4, -1}), doctest::Contains("the area is empty"));
        for (const rect outside : {rect{-1, 0, 2, 2}, rect{0, -1, 2, 2}, rect{3, 0, 2, 1}, rect{0, 2, 1, 2},
                                   rect{std::numeric_limits <int>::max(), 0, 1, 1}}) {
            CHECK_THROWS_WITH((void) make_bitmask(img, outside), doctest::Contains("is not inside the image of 4 x 3"));
        }
        CHECK_THROWS_WITH((void) make_bitmask(image{}, rect{0, 0, 1, 1}),
                          doctest::Contains("is not inside the image of 0 x 0"));
    }
}
