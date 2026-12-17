//
// slice_image / slice_grid: a sheet cut into an image_bank -- each picture a copy of its area in
// the sheet's own format, palette and colour key, partial alpha and keyed pixels as they were,
// whatever modulation the sheet carries; picture i has id i and the pivot given; slice_grid
// takes whole cells row by row past the margin, a spacing apart, as many as asked, counted as
// Tiled counts them; what does not fit fails loudly.
//
#include <doctest/doctest.h>

#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/image_slicer.hh>
#include <neutrino/video/image/palette.hh>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    // Every pixel of the RGBA sheet has a colour of its own, alpha included.
    color rgba_at(int x, int y) {
        return color{static_cast <std::uint8_t>(10 * x), static_cast <std::uint8_t>(10 * y), 77,
                     static_cast <std::uint8_t>(100 + x + y)};
    }

    image rgba_sheet(dim size) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, rgba_at(x, y));
            }
        }
        return std::move(b).build();
    }

    color pixel(const image& img, int x, int y) {
        const auto c = img.get_pixel(x, y);
        REQUIRE(c.has_value());
        return *c;
    }

    bool same(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    // @p piece is area @p area of rgba_sheet(), pixel for pixel.
    void check_rgba_piece(const image& piece, const rect& area) {
        REQUIRE(piece.width() == static_cast <std::size_t>(area.w));
        REQUIRE(piece.height() == static_cast <std::size_t>(area.h));
        for (int y = 0; y < area.h; ++y) {
            for (int x = 0; x < area.w; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(same(pixel(piece, x, y), rgba_at(area.x + x, area.y + y)));
            }
        }
    }

    palette ramp(int entries) {
        std::vector <std::uint8_t> bytes;
        for (int i = 0; i < entries; ++i) {
            const auto v = static_cast <std::uint8_t>(i * 7);
            bytes.insert(bytes.end(), {v, static_cast <std::uint8_t>(255 - v), v});
        }
        return load_palette(bytes, palette_encoding::rgb8);
    }

    std::uint8_t index_at(const image& img, int x, int y) {
        return static_cast <const std::uint8_t*>(img.get_pixels())[static_cast <std::size_t>(y) * img.pitch() + x];
    }

    // An indexed sheet whose colour key is index 31; every other pixel's index, 1 to 30, is its
    // own. The key is not 0, the index a new picture starts with, so a keyed pixel left out of
    // the copy shows.
    constexpr std::uint8_t sheet_key = 31;

    std::uint8_t index_of(int x, int y) {
        return (x + 2 * y) % 5 == 0 ? sheet_key : static_cast <std::uint8_t>(1 + (x + 3 * y) % 30);
    }

    image indexed_sheet(const palette& pal, dim size) {
        auto b = indexed_image_builder(size, pal, sheet_key);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, index_of(x, y));
            }
        }
        return std::move(b).build();
    }
}

TEST_SUITE("neutrino::video slice_image") {
    TEST_CASE("each area becomes a picture, in order, with id i and the pivot given") {
        const image sheet = rgba_sheet({12, 8});
        const std::vector <rect> areas{{0, 0, 3, 2}, {5, 1, 4, 6}, {11, 7, 1, 1}, {4, 0, 3, 3}};
        const image_bank bank = slice_image(sheet, areas, anchor::bottom_centre);
        REQUIRE(bank.entries.size() == areas.size());
        for (std::size_t i = 0; i < areas.size(); ++i) {
            CAPTURE(i);
            CHECK(bank.entries[i].id == i);
            CHECK(bank.entries[i].pivot == anchor::bottom_centre);
            CHECK(bank.entries[i].pixels.format() == sheet.format());
            check_rgba_piece(bank.entries[i].pixels, areas[i]);
        }
    }

    TEST_CASE("the pivot is the top-left unless given; areas may overlap; none gives an empty bank") {
        const image sheet = rgba_sheet({6, 6});
        const std::vector <rect> areas{{0, 0, 4, 4}, {2, 2, 4, 4}};
        const image_bank bank = slice_image(sheet, areas);
        REQUIRE(bank.entries.size() == 2);
        CHECK(bank.entries[0].pivot == anchor::top_left);
        check_rgba_piece(bank.entries[1].pixels, areas[1]);
        CHECK(slice_image(sheet, std::vector <rect>{}).entries.empty());
    }

    TEST_CASE("an indexed sheet gives indexed pictures with its palette and colour key, keyed pixels kept") {
        const palette pal = ramp(32);
        const image sheet = indexed_sheet(pal, {10, 6});
        const rect area{3, 1, 5, 4};
        const image_bank bank = slice_image(sheet, std::vector <rect>{area});
        REQUIRE(bank.entries.size() == 1);
        const image& piece = bank.entries[0].pixels;
        CHECK(piece.format() == pixel_format::INDEX8);
        CHECK(piece.color_key() == sheet.color_key());
        REQUIRE(piece.get_palette());
        CHECK(piece.get_palette().to_vector() == sheet.get_palette().to_vector());
        bool keyed = false;
        for (int y = 0; y < area.h; ++y) {
            for (int x = 0; x < area.w; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(index_at(piece, x, y) == index_of(area.x + x, area.y + y));
                keyed = keyed || index_of(area.x + x, area.y + y) == sheet_key;
            }
        }
        CHECK(keyed); // the area holds keyed pixels, and they were copied as the key
    }

    TEST_CASE("an indexed sheet whose colours are all white keeps its indices") {
        // SDL's surface conversion refuses such a palette ("Empty destination palette").
        const palette white = load_palette(std::vector <std::uint8_t>(32 * 3, 255), palette_encoding::rgb8);
        const image sheet = indexed_sheet(white, {10, 6});
        const rect area{1, 1, 6, 4};
        const image_bank bank = slice_image(sheet, std::vector <rect>{area});
        REQUIRE(bank.entries.size() == 1);
        for (int y = 0; y < area.h; ++y) {
            for (int x = 0; x < area.w; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(index_at(bank.entries[0].pixels, x, y) == index_of(area.x + x, area.y + y));
            }
        }
    }

    TEST_CASE("a padded format is copied whole: every byte of every pixel") {
        // RGB888 (XRGB8888) holds 24 bits of colour in 4 bytes a pixel.
        auto converted = rgba_sheet({8, 2}).convert(pixel_format::RGB888);
        REQUIRE(converted.has_value());
        const image_bank bank = slice_grid(*converted, {.cell = {2, 2}});
        REQUIRE(bank.entries.size() == 4);
        for (std::size_t i = 0; i < 4; ++i) {
            for (int y = 0; y < 2; ++y) {
                for (int x = 0; x < 2; ++x) {
                    CAPTURE(i);
                    CAPTURE(x);
                    CAPTURE(y);
                    const color got = pixel(bank.entries[i].pixels, x, y);
                    const color want = rgba_at(static_cast <int>(2 * i) + x, y);
                    CHECK((got.r == want.r && got.g == want.g && got.b == want.b));
                }
            }
        }
    }

    TEST_CASE("a colour sheet keeps its colour key and the keyed pixels' colour") {
        const rect area{2, 1, 3, 3};
        SUBCASE("with an alpha channel, every pixel as it was, the keyed one's alpha too") {
            image sheet = rgba_sheet({6, 4});
            REQUIRE(sheet.set_color_key(rgba_at(3, 2)).has_value());
            const image_bank bank = slice_image(sheet, std::vector <rect>{area});
            REQUIRE(bank.entries.size() == 1);
            const image& piece = bank.entries[0].pixels;
            CHECK(piece.color_key() == sheet.color_key());
            check_rgba_piece(piece, area); // the keyed (3, 2) included
        }
        SUBCASE("without one, every pixel as it was") {
            auto converted = rgba_sheet({6, 4}).convert(pixel_format::RGB24);
            REQUIRE(converted.has_value());
            image sheet = std::move(*converted);
            REQUIRE(sheet.set_color_key(color{30, 20, 77, 255}).has_value()); // rgba_at(3, 2)'s colour
            const image_bank bank = slice_image(sheet, std::vector <rect>{area});
            REQUIRE(bank.entries.size() == 1);
            const image& piece = bank.entries[0].pixels;
            CHECK(piece.format() == pixel_format::RGB24);
            CHECK(piece.color_key() == sheet.color_key());
            for (int y = 0; y < area.h; ++y) {
                for (int x = 0; x < area.w; ++x) {
                    CAPTURE(x);
                    CAPTURE(y);
                    const color got = pixel(piece, x, y);
                    const color want = rgba_at(area.x + x, area.y + y);
                    CHECK((got.r == want.r && got.g == want.g && got.b == want.b)); // the keyed one too
                }
            }
        }
    }

    TEST_CASE("a modulated sheet gives its own pixels, not tinted ones") {
        image sheet = rgba_sheet({6, 4});
        REQUIRE(sheet.set_color_mod(color{255, 0, 0, 255}).has_value());
        REQUIRE(sheet.set_alpha_mod(64).has_value());
        const rect area{1, 1, 4, 3};
        const image_bank bank = slice_image(sheet, std::vector <rect>{area});
        REQUIRE(bank.entries.size() == 1);
        check_rgba_piece(bank.entries[0].pixels, area);
    }

    TEST_CASE("a sheet of under 8 bits per pixel fails, and says so, whatever is asked of it") {
        auto sheet = image::create_rgb(8, 8, pixel_format::INDEX4MSB);
        REQUIRE(sheet.has_value());
        CHECK_THROWS_WITH(static_cast <void>(slice_image(*sheet, std::vector <rect>{{0, 0, 2, 2}})),
                          doctest::Contains("under 8 bits per pixel"));
        CHECK_THROWS_WITH(static_cast <void>(slice_image(*sheet, std::vector <rect>{})),
                          doctest::Contains("under 8 bits per pixel"));
        CHECK_THROWS_WITH(static_cast <void>(slice_grid(*sheet, {.cell = {2, 2}, .count = 0})),
                          doctest::Contains("under 8 bits per pixel"));
    }

    TEST_CASE("the sheet is not changed") {
        const palette pal = ramp(32);
        const image sheet = indexed_sheet(pal, {6, 4});
        const auto key = sheet.color_key();
        static_cast <void>(slice_image(sheet, std::vector <rect>{{0, 0, 2, 2}}));
        CHECK(sheet.color_key() == key);
        CHECK(index_at(sheet, 0, 0) == index_of(0, 0));
    }

    TEST_CASE("an empty area, or one not inside the sheet, fails") {
        const image sheet = rgba_sheet({8, 8});
        const auto slices = [&](rect a) { return slice_image(sheet, std::vector <rect>{{0, 0, 2, 2}, a}); };
        CHECK_THROWS_AS(static_cast <void>(slices({0, 0, 0, 2})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slices({0, 0, 2, -1})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slices({-1, 0, 2, 2})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slices({7, 0, 2, 2})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slices({0, 7, 1, 2})), std::runtime_error);
        CHECK_NOTHROW(static_cast <void>(slices({6, 6, 2, 2})));
    }
}

TEST_SUITE("neutrino::video slice_grid") {
    TEST_CASE("whole cells, row by row") {
        const image sheet = rgba_sheet({10, 7}); // 3 x 2 cells of 3 x 3; a column and a row left over
        const image_bank bank = slice_grid(sheet, {.cell = {3, 3}}, anchor::centre);
        REQUIRE(bank.entries.size() == 6);
        for (std::size_t i = 0; i < 6; ++i) {
            CAPTURE(i);
            const int column = static_cast <int>(i % 3);
            const int row = static_cast <int>(i / 3);
            CHECK(bank.entries[i].id == i);
            CHECK(bank.entries[i].pivot == anchor::centre);
            check_rgba_piece(bank.entries[i].pixels, rect{3 * column, 3 * row, 3, 3});
        }
    }

    TEST_CASE("the margin comes before the first cell and the spacing between the cells, as in Tiled") {
        // margin 1, spacing 2, cells 2 x 3: across 1 + 2 + 2 + 2 = 7, down 1 + 3 + 2 + 3 = 9. As in
        // Tiled (Tileset::columnCountForWidth), no margin is needed at the right or the bottom.
        const image sheet = rgba_sheet({7, 9});
        const image_bank bank = slice_grid(sheet, {.cell = {2, 3}, .margin = 1, .spacing = 2});
        REQUIRE(bank.entries.size() == 4);
        check_rgba_piece(bank.entries[0].pixels, rect{1, 1, 2, 3});
        check_rgba_piece(bank.entries[1].pixels, rect{5, 1, 2, 3});
        check_rgba_piece(bank.entries[2].pixels, rect{1, 6, 2, 3});
        check_rgba_piece(bank.entries[3].pixels, rect{5, 6, 2, 3});
        // A pixel short across, the second column is not whole; a margin all round changes nothing.
        CHECK(slice_grid(rgba_sheet({6, 9}), {.cell = {2, 3}, .margin = 1, .spacing = 2}).entries.size() == 2);
        CHECK(slice_grid(rgba_sheet({8, 10}), {.cell = {2, 3}, .margin = 1, .spacing = 2}).entries.size() == 4);
    }

    TEST_CASE("huge spacing leaves one cell, and its corner is where it should be") {
        const image_bank bank = slice_grid(rgba_sheet({5, 5}), {.cell = {3, 3}, .margin = 1, .spacing = 2147483000});
        REQUIRE(bank.entries.size() == 1);
        check_rgba_piece(bank.entries[0].pixels, rect{1, 1, 3, 3});
    }

    TEST_CASE("a count takes that many cells, row by row") {
        const image sheet = rgba_sheet({9, 6});
        const image_bank bank = slice_grid(sheet, {.cell = {3, 3}, .count = 4});
        REQUIRE(bank.entries.size() == 4);
        check_rgba_piece(bank.entries[3].pixels, rect{0, 3, 3, 3});
        CHECK(slice_grid(sheet, {.cell = {3, 3}, .count = 0}).entries.empty());
        CHECK(slice_grid(sheet, {.cell = {3, 3}, .count = 6}).entries.size() == 6);
    }

    TEST_CASE("an indexed sheet gives indexed cells") {
        const palette pal = ramp(32);
        const image sheet = indexed_sheet(pal, {8, 4});
        const image_bank bank = slice_grid(sheet, {.cell = {4, 4}});
        REQUIRE(bank.entries.size() == 2);
        CHECK(bank.entries[1].pixels.format() == pixel_format::INDEX8);
        CHECK(bank.entries[1].pixels.color_key() == sheet.color_key());
        CHECK(index_at(bank.entries[1].pixels, 1, 2) == index_of(5, 2));
    }

    TEST_CASE("what does not fit fails") {
        const image sheet = rgba_sheet({8, 8});
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {0, 4}})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {4, -1}})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {4, 4}, .margin = -1})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {4, 4}, .spacing = -1})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {9, 4}})), std::runtime_error);   // no whole cell
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {4, 4}, .margin = 5})), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(slice_grid(sheet, {.cell = {4, 4}, .count = 5})), std::runtime_error);
        // Asked for none, a sheet with no whole cell gives none.
        CHECK(slice_grid(sheet, {.cell = {9, 4}, .count = 0}).entries.empty());
    }
}
