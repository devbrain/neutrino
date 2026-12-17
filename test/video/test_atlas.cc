//
// atlas: an owner, as a font is -- the atlas is released when it goes, moves hand it over, and
// a temporary gives neither its id nor an address; address() checks its range; every picture
// keeps the pivot it was built with, and get_picture_properties() gives it in the picture's
// pixels. The filter reaches every page texture, defaults to linear, and changes how a picture
// is sampled when drawn scaled; an indexed bank with a colour key reaches the GPU with the key
// transparent, its palette colours intact, and tint multiplying them.
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/image/image_bank_builder.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "image_atlas_access.hh"
#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"

#include <sdlpp/video/texture.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    image solid_rgba(dim size, color c) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; y++) {
            for (int x = 0; x < size.width; x++) {
                b.set(x, y, c);
            }
        }
        return std::move(b).build();
    }

    // Two 8x8 pictures under a 10x10 page cap (8 + 2 gutter): one picture per page.
    image_atlas two_page_atlas() {
        image_bank bank;
        bank.entries.push_back({solid_rgba({8, 8}, colors::red), 0});
        bank.entries.push_back({solid_rgba({8, 8}, colors::blue), 1});
        return build_atlas(bank, std::nullopt, dim{10, 10});
    }

    sdlpp::scale_mode page_scale_mode(atlas_id atlas, std::size_t picture) {
        const auto& page = require_texture_registry().get(atlas, picture).first;
        const auto mode = page.native().get_scale_mode();
        REQUIRE(mode.has_value());
        return *mode;
    }

    bool is_one_of(const color& c, const color& a, const color& b) {
        const auto same = [&](const color& o) { return c.r == o.r && c.g == o.g && c.b == o.b; };
        return same(a) || same(b);
    }

    // Draw a 2x1 red|blue picture stretched to 20x2 and report whether every pixel of the
    // stretched row is exactly red or blue (no blended texels).
    bool scaled_picture_keeps_texels(texture_filter filter) {
        auto b = rgba_image_builder({2, 1});
        b.set(0, 0, colors::red);
        b.set(1, 0, colors::blue);
        image_bank bank;
        bank.entries.push_back({std::move(b).build(), 0});
        const atlas uploaded = atlas::create(build_atlas(bank), atlas_texture_format::rgba, filter);

        auto target = texture::create(dim{24, 4}, texture_access::target);
        REQUIRE(target.has_value());
        bool keeps = true;
        {
            const auto bound = target->bind(colors::black);
            const auto [page, src] = require_texture_registry().get(uploaded, 0);
            texture_draw_params params;
            params.src = src;
            draw_texture(page, render_rect{0.0f, 0.0f, 20.0f, 2.0f}, params);
            const image frame = get_renderer().read_pixels().value();
            for (int x = 0; x < 20; x++) {
                const auto px = frame.get_pixel(x, 0);
                REQUIRE(px.has_value());
                keeps = keeps && is_one_of(*px, colors::red, colors::blue);
            }
        }
        return keeps;
    }

    // An indexed "glyph" font: index 0 is the transparent key (a loud magenta, so a leak shows),
    // 1 and 2 are the authored colours.
    constexpr std::uint8_t key = 0;
    constexpr color key_colour{255, 0, 255, 255};
    constexpr color ink_a{200, 100, 50, 255};
    constexpr color ink_b{40, 160, 220, 255};
    constexpr color background{0, 128, 0, 255};

    palette glyph_palette() {
        const std::array <std::uint8_t, 9> rgb{key_colour.r, key_colour.g, key_colour.b,
                                               ink_a.r, ink_a.g, ink_a.b,
                                               ink_b.r, ink_b.g, ink_b.b};
        return load_palette(rgb, palette_encoding::rgb8);
    }

    // 4x4 glyph: a keyed one-pixel border around a 2x2 centre, left column ink_a, right ink_b.
    // The keyed border is what build_atlas extrudes into the gutter.
    image keyed_glyph(const palette& pal) {
        auto b = indexed_image_builder({4, 4}, pal, key);
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 4; x++) {
                const bool centre = x >= 1 && x <= 2 && y >= 1 && y <= 2;
                b.set(x, y, centre ? static_cast <std::uint8_t>(x) : key);
            }
        }
        return std::move(b).build();
    }

    image_atlas keyed_glyph_atlas() {
        const palette pal = glyph_palette();
        image_bank bank;
        bank.entries.push_back({keyed_glyph(pal), 0});
        bank.entries.push_back({keyed_glyph(pal), 1});
        return build_atlas(bank);
    }

    bool same_rgb(const color& c, const color& expected, int tolerance = 0) {
        const auto near = [&](std::uint8_t a, std::uint8_t b) { return std::abs(int{a} - int{b}) <= tolerance; };
        return near(c.r, expected.r) && near(c.g, expected.g) && near(c.b, expected.b);
    }

    // Draw picture 0 of @p atlas at x2 into a 12x12 target cleared to the background, with
    // @p tint, and return the frame. The picture covers (0, 0)..(8, 8).
    image draw_glyph_x2(atlas_id atlas, const color& tint) {
        auto target = texture::create(dim{12, 12}, texture_access::target);
        REQUIRE(target.has_value());
        const auto bound = target->bind(background);
        const auto [page, src] = require_texture_registry().get(atlas, 0);
        texture_draw_params params;
        params.src = src;
        params.tint = tint;
        draw_texture(page, render_rect{0.0f, 0.0f, 8.0f, 8.0f}, params);
        return get_renderer().read_pixels().value();
    }

    color frame_pixel(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    // The keyed border (2 px wide at x2) and everything past the picture show the background;
    // the centre shows the palette colours multiplied by @p tint.
    void check_keyed_glyph(const image& frame, const color& tint) {
        const auto scaled = [&](const color& c) {
            return color{static_cast <std::uint8_t>(c.r * tint.r / 255), static_cast <std::uint8_t>(c.g * tint.g / 255),
                         static_cast <std::uint8_t>(c.b * tint.b / 255), 255};
        };
        for (int y = 0; y < 12; y++) {
            for (int x = 0; x < 12; x++) {
                const color px = frame_pixel(frame, x, y);
                CAPTURE(x);
                CAPTURE(y);
                const bool centre = x >= 2 && x <= 5 && y >= 2 && y <= 5;
                if (!centre) {
                    CHECK(same_rgb(px, background));
                } else {
                    CHECK(same_rgb(px, scaled(x <= 3 ? ink_a : ink_b), 1));
                }
            }
        }
    }
}

TEST_SUITE("neutrino::video atlas filter") {
    TEST_CASE("pages are linear-filtered by default") {
        neutrino::test::test_application app("atlas filter default");
        auto cpu = two_page_atlas();
        REQUIRE(atlas_test::page_count(cpu) == 2);
        const atlas uploaded = atlas::create(std::move(cpu));
        CHECK(page_scale_mode(uploaded, 0) == sdlpp::scale_mode::linear);
        CHECK(page_scale_mode(uploaded, 1) == sdlpp::scale_mode::linear);
    }

    TEST_CASE("the requested filter reaches every page") {
        neutrino::test::test_application app("atlas filter pages");
        const auto check = [](texture_filter filter, sdlpp::scale_mode expected) {
            const atlas uploaded = atlas::create(two_page_atlas(), atlas_texture_format::automatic, filter);
            CHECK(page_scale_mode(uploaded, 0) == expected);
            CHECK(page_scale_mode(uploaded, 1) == expected);
        };
        check(texture_filter::nearest, sdlpp::scale_mode::nearest);
        check(texture_filter::linear, sdlpp::scale_mode::linear);
        check(texture_filter::pixelart, sdlpp::scale_mode::pixelart);
    }

    TEST_CASE("nearest keeps texels when a picture is drawn scaled; linear blends them") {
        neutrino::test::test_application app("atlas filter sampling");
        CHECK(scaled_picture_keeps_texels(texture_filter::nearest));
        CHECK_FALSE(scaled_picture_keeps_texels(texture_filter::linear));
    }
}

TEST_SUITE("neutrino::video atlas indexed banks") {
    TEST_CASE("an indexed bank with a colour key stays INDEX8 on the CPU") {
        const image_atlas cpu = keyed_glyph_atlas();
        REQUIRE(atlas_test::page_count(cpu) == 1);
        CHECK(atlas_test::page(cpu, 0).format() == pixel_format::INDEX8);
    }

    TEST_CASE("after upload the key is transparent and the palette colours are intact") {
        neutrino::test::test_application app("indexed atlas upload");
        SUBCASE("automatic upload format") {
            const atlas uploaded = atlas::create(keyed_glyph_atlas(), atlas_texture_format::automatic,
                                                 texture_filter::nearest);
            check_keyed_glyph(draw_glyph_x2(uploaded, colors::white), colors::white);
        }
        SUBCASE("explicit RGBA upload format") {
            const atlas uploaded = atlas::create(keyed_glyph_atlas(), atlas_texture_format::rgba,
                                                 texture_filter::nearest);
            check_keyed_glyph(draw_glyph_x2(uploaded, colors::white), colors::white);
        }
    }

    TEST_CASE("an indexed bank of a palette of only white uploads, in any upload format") {
        // SDL's surface conversion refuses such a palette ("Empty destination palette").
        neutrino::test::test_application app("indexed atlas white palette");
        const palette white = load_palette(std::vector <std::uint8_t>(4 * 3, 255), palette_encoding::rgb8);
        for (const atlas_texture_format format : {atlas_texture_format::automatic, atlas_texture_format::indexed8,
                                                  atlas_texture_format::rgba}) {
            CAPTURE(static_cast <int>(format));
            auto b = indexed_image_builder({2, 2}, white, std::nullopt);
            b.set(1, 1, std::uint8_t{2});
            image_bank bank;
            bank.entries.push_back({std::move(b).build(), 0});
            CHECK_NOTHROW(static_cast <void>(atlas::create(build_atlas(bank), format, texture_filter::nearest)));
        }
    }

    TEST_CASE("a tint multiplies the authored colours and leaves the key transparent") {
        neutrino::test::test_application app("indexed atlas tint");
        const atlas uploaded = atlas::create(keyed_glyph_atlas(), atlas_texture_format::rgba,
                                             texture_filter::nearest);
        const color tint{128, 255, 64, 255};
        check_keyed_glyph(draw_glyph_x2(uploaded, tint), tint);
    }
}

// What a temporary cannot give: an id or an address of an atlas gone at the end of the line.
static_assert(std::is_convertible_v <const atlas&, atlas_id>);
static_assert(!std::is_convertible_v <atlas, atlas_id>);
static_assert(!std::is_constructible_v <atlas_id, atlas>);
template<typename A>
concept names_pictures = requires (A&& a) { std::forward <A>(a).address(0); };
static_assert(names_pictures <const atlas&>);
static_assert(!names_pictures <atlas>);
static_assert(!std::is_copy_constructible_v <atlas> && !std::is_copy_assignable_v <atlas>);
static_assert(std::is_nothrow_move_constructible_v <atlas> && std::is_nothrow_move_assignable_v <atlas>);
static_assert(!std::is_default_constructible_v <atlas>);

TEST_SUITE("neutrino::video atlas owner") {
    TEST_CASE("an atlas is uploaded under its CPU atlas's id and released when it goes") {
        neutrino::test::test_application app("atlas lifetime");
        auto cpu = two_page_atlas();
        const atlas_id id = cpu.id();
        const atlas_address second = cpu.address(1);
        std::optional <atlas> uploaded = atlas::create(std::move(cpu));
        CHECK(atlas_id{*uploaded} == id);
        CHECK(require_texture_registry().contains(id));
        CHECK(uploaded->address(1).atlas == second.atlas);
        CHECK(uploaded->address(1).picture_idx == second.picture_idx);

        uploaded.reset();
        CHECK_FALSE(require_texture_registry().contains(id));
        // A picture of an atlas that went fails loudly, as a font that went does.
        CHECK_THROWS_WITH(static_cast <void>(get_picture_properties(second)), doctest::Contains("does not exist"));
        auto target = texture::create(dim{8, 8}, texture_access::target);
        REQUIRE(target.has_value());
        const auto bound = target->bind(colors::black);
        CHECK_THROWS_WITH(draw_picture(point{0, 0}, second), doctest::Contains("does not exist"));
    }

    TEST_CASE("a move hands the atlas over; a move-assignment releases the one it replaces") {
        neutrino::test::test_application app("atlas moves");
        atlas a = atlas::create(two_page_atlas());
        const atlas_id first = a;
        atlas b = std::move(a);
        CHECK(atlas_id{b} == first);
        CHECK_FALSE(atlas_id{a}.valid()); // NOLINT(bugprone-use-after-move): moved from, it holds none
        CHECK_THROWS_WITH(static_cast <void>(a.address(0)), doctest::Contains("does not exist")); // NOLINT(bugprone-use-after-move)
        CHECK(require_texture_registry().contains(first));

        atlas c = atlas::create(two_page_atlas());
        const atlas_id second = c;
        b = std::move(c);
        CHECK(atlas_id{b} == second);
        CHECK_FALSE(require_texture_registry().contains(first));
        CHECK(require_texture_registry().contains(second));

        // Atlases kept in a vector stay registered as it grows.
        std::vector <atlas> kept;
        std::vector <atlas_id> ids;
        for (int i = 0; i < 9; ++i) {
            ids.push_back(kept.emplace_back(atlas::create(two_page_atlas())));
        }
        for (const atlas_id id : ids) {
            CHECK(require_texture_registry().contains(id));
        }
    }

    TEST_CASE("an atlas going after the application has nothing left to release") {
        std::optional <atlas> outliving;
        {
            neutrino::test::test_application app("atlas after teardown");
            outliving = atlas::create(two_page_atlas());
        }
        CHECK_NOTHROW(outliving.reset());
    }

    TEST_CASE("address() names a picture in range") {
        neutrino::test::test_application app("atlas address range");
        const atlas uploaded = atlas::create(two_page_atlas());
        CHECK(uploaded.address(0).picture_idx == 0);
        CHECK(uploaded.address(1).picture_idx == 1);
        CHECK_THROWS_WITH(static_cast <void>(uploaded.address(2)), doctest::Contains("out of range"));
    }
}

TEST_SUITE("neutrino::video atlas pivots") {
    TEST_CASE("every picture keeps the pivot it was built with, given in its own pixels") {
        neutrino::test::test_application app("atlas pivots");
        image_bank bank;
        bank.entries.push_back({solid_rgba({4, 6}, colors::red), 7});                            // top-left by default
        bank.entries.push_back({solid_rgba({3, 3}, colors::red), 8, anchor::centre});            // between pixels
        bank.entries.push_back({solid_rgba({4, 6}, colors::red), 9, anchor::bottom_centre});
        bank.entries.push_back({solid_rgba({4, 6}, colors::red), 10, anchor::pixel(1.0f, 5.0f)});
        bank.entries.push_back({solid_rgba({4, 6}, colors::red), 11, anchor::pixel(-3.0f, 9.0f)}); // outside it
        const atlas uploaded = atlas::create(build_atlas(bank));

        const auto props = [&](std::size_t i) { return get_picture_properties(uploaded.address(i)); };
        CHECK(props(0).rect == rect{0, 0, 4, 6});
        CHECK(props(0).pivot == fpoint{0.0f, 0.0f});
        CHECK(props(1).rect == rect{0, 0, 3, 3});
        CHECK(props(1).pivot == fpoint{1.5f, 1.5f});
        CHECK(props(2).pivot == fpoint{2.0f, 6.0f});
        CHECK(props(3).pivot == fpoint{1.0f, 5.0f});
        CHECK(props(4).pivot == fpoint{-3.0f, 9.0f});
    }

    TEST_CASE("image_bank_builder gives each picture the pivot it is added with") {
        neutrino::test::test_application app("atlas pivots from the builder");
        rgba_image_bank_builder b;
        b.add(b.next({4, 2}), 0);
        b.add(b.next({4, 2}), 1, anchor::centre_right);
        const atlas uploaded = atlas::create(build_atlas(std::move(b).build()));
        CHECK(get_picture_properties(uploaded.address(0)).pivot == fpoint{0.0f, 0.0f});
        CHECK(get_picture_properties(uploaded.address(1)).pivot == fpoint{4.0f, 1.0f});
    }

    TEST_CASE("a pivot that is not finite fails when the atlas is built") {
        image_bank bank;
        bank.entries.push_back({solid_rgba({2, 2}, colors::red), 0});
        bank.entries.push_back({solid_rgba({2, 2}, colors::red), 1,
                                anchor::pixel(std::numeric_limits <float>::quiet_NaN(), 0.0f)});
        CHECK_THROWS_WITH(static_cast <void>(build_atlas(bank)), doctest::Contains("pivot of picture 1"));
        bank.entries[1].pivot = anchor::fraction(0.5f, std::numeric_limits <float>::infinity());
        CHECK_THROWS_WITH(static_cast <void>(build_atlas(bank)), doctest::Contains("pivot of picture 1"));
    }

    TEST_CASE("an empty picture has properties too, in an atlas of pages or of none") {
        neutrino::test::test_application app("atlas empty pictures");
        image_bank only_empty;
        only_empty.entries.push_back({image{}, 0, anchor::centre});
        const atlas none = atlas::create(build_atlas(only_empty));
        CHECK(get_picture_properties(none.address(0)).rect == rect{0, 0, 0, 0});
        CHECK(get_picture_properties(none.address(0)).pivot == fpoint{0.0f, 0.0f});

        image_bank mixed;
        mixed.entries.push_back({solid_rgba({2, 2}, colors::red), 0});
        mixed.entries.push_back({image{}, 1});
        const atlas some = atlas::create(build_atlas(mixed));
        CHECK(get_picture_properties(some.address(1)).rect == rect{0, 0, 0, 0});
    }

    TEST_CASE("one image as an atlas is held by its top-left") {
        neutrino::test::test_application app("atlas pivot of one image");
        const atlas uploaded = atlas::create(build_atlas(solid_rgba({5, 3}, colors::blue)));
        const picture_properties p = get_picture_properties(uploaded.address(0));
        CHECK(p.rect == rect{0, 0, 5, 3});
        CHECK(p.pivot == fpoint{0.0f, 0.0f});
    }
}
