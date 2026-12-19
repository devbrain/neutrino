//
// draw_picture: an atlas picture held by its pivot (unset: the top-left), at a point (the pivot
// on the point) or fitted into a rectangle (stretch, aspect, centre; the pivot where the fit puts
// it, flip inside the box). Scale and rotation work about the pivot in both forms; flip carries
// it along. Tint, and an in-place crop. Pixels are read back from an offscreen target, so every
// placement rule is checked where it lands.
//
// The software renderer the tests run on turns an axis-aligned quad drawn as geometry back into
// a plain copy (SDL_SW_RenderGeometryRaw in SDL_render.c), keeping only its top-left and
// bottom-right texture coordinates, so it draws a diagonal flip unswapped. For diagonal flips
// these tests check where the picture lands; what is drawn is the sprite path's (the parity case).
//
#include <doctest/doctest.h>

#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include "video/world/draw_sheet_sprite.hh"
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/world/sprite_sheet.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int target_size = 32;

    // Every pixel of a test picture has a colour of its own: red from the column, green from
    // the row.
    color pixel_of(int x, int y) {
        return color{static_cast <std::uint8_t>(40 + 50 * x), static_cast <std::uint8_t>(40 + 50 * y), 200, 255};
    }

    image picture_image(dim size) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, pixel_of(x, y));
            }
        }
        return std::move(b).build();
    }

    // An uploaded picture of @p size, nearest-filtered so scaled pixels keep their colour.
    atlas make_picture(dim size = {4, 4}) {
        return atlas::create(build_atlas(picture_image(size)), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // make_picture(), held by @p pivot of its own.
    atlas make_held_picture(anchor pivot, dim size = {4, 4}) {
        image_bank bank;
        bank.entries.push_back({picture_image(size), 0, pivot});
        return atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // A target to draw into, cleared to black; frame() reads it back.
    class target {
        public:
            target()
                : m_texture(make()), m_scope(m_texture.bind(colors::black)) {
            }

            [[nodiscard]] image frame() const {
                return get_renderer().read_pixels().value();
            }

        private:
            [[nodiscard]] static texture make() {
                auto t = texture::create(dim{target_size, target_size}, texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            texture m_texture;
            renderer_target_scope m_scope; // after m_texture: unbinds before it is destroyed
    };

    // What @p draw leaves on a fresh target.
    image drawn(const std::function <void()>& draw) {
        const target t;
        draw();
        return t.frame();
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool same_rgb(const color& a, const color& b, int tolerance = 0) {
        const auto near = [&](std::uint8_t p, std::uint8_t q) { return std::abs(int{p} - int{q}) <= tolerance; };
        return near(a.r, b.r) && near(a.g, b.g) && near(a.b, b.b);
    }

    bool lit(const image& frame, int x, int y) {
        return !same_rgb(at(frame, x, y), colors::black);
    }

    int lit_count(const image& frame) {
        int n = 0;
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                n += lit(frame, x, y) ? 1 : 0;
            }
        }
        return n;
    }

    bool same_frames(const image& a, const image& b) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }

    // Exactly the pixels of @p box are lit.
    bool lit_box(const image& frame, const rect& box) {
        for (int y = 0; y < target_size; ++y) {
            for (int x = 0; x < target_size; ++x) {
                const bool inside = x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
                if (lit(frame, x, y) != inside) {
                    return false;
                }
            }
        }
        return true;
    }

    // Picture pixel (x, y) of a picture of @p size, for each x in [x0, x1) and y in [y0, y1),
    // is where @p where puts it.
    void check_placed(const image& frame, int x0, int x1, int y0, int y1,
                      const std::function <point(int, int)>& where) {
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const point p = where(x, y);
                CAPTURE(x);
                CAPTURE(y);
                CAPTURE(p.x);
                CAPTURE(p.y);
                CHECK(same_rgb(at(frame, p.x, p.y), pixel_of(x, y)));
            }
        }
    }

    void check_placed(const image& frame, dim size, const std::function <point(int, int)>& where) {
        check_placed(frame, 0, size.width, 0, size.height, where);
    }

    class snap_scope {
        public:
            explicit snap_scope(pixel_snap mode)
                : m_prev(get_pixel_snap()) {
                set_pixel_snap(mode);
            }

            ~snap_scope() { set_pixel_snap(m_prev); }

            snap_scope(const snap_scope&) = delete;
            snap_scope& operator=(const snap_scope&) = delete;

        private:
            pixel_snap m_prev;
    };
}

TEST_SUITE("neutrino::video::draw_picture") {
    TEST_CASE("at a point: the picture's top-left is at the point") {
        test::test_application app("draw_picture at a point");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        const image frame = drawn([&] { draw_picture(point{8, 8}, picture); });
        check_placed(frame, {4, 4}, [](int x, int y) { return point{8 + x, 8 + y}; });
        CHECK(lit_count(frame) == 16);
    }

    TEST_CASE("any picture of an atlas, wherever it was packed") {
        test::test_application app("draw_picture picks one picture");
        image_bank bank;
        bank.entries.push_back({picture_image({2, 2}), 0});
        bank.entries.push_back({picture_image({3, 3}), 1});
        bank.entries.push_back({picture_image({5, 2}), 2});
        const atlas uploaded = atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
        const atlas_address second = uploaded.address(1);
        const atlas_address third = uploaded.address(2);

        const image a = drawn([&] { draw_picture(point{8, 8}, second); });
        check_placed(a, {3, 3}, [](int x, int y) { return point{8 + x, 8 + y}; });
        CHECK(lit_count(a) == 9);

        const image b = drawn([&] { draw_picture(point{8, 8}, third); });
        check_placed(b, {5, 2}, [](int x, int y) { return point{8 + x, 8 + y}; });
        CHECK(lit_count(b) == 10);
    }

    TEST_CASE("the render_pos form snaps to whole pixels under pixel_snap::logical") {
        test::test_application app("draw_picture float position");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);
        const snap_scope snap(pixel_snap::logical);

        const image whole = drawn([&] { draw_picture(point{8, 8}, picture); });
        const image fractional = drawn([&] { draw_picture(render_pos{8.4f, 7.6f}, picture); });
        CHECK(same_frames(whole, fractional));
    }

    TEST_CASE("scale works about the top-left") {
        test::test_application app("draw_picture scale");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        const image frame = drawn([&] { draw_picture(point{8, 8}, picture, {.scale = 2.0f}); });
        for (const point d : {point{0, 0}, point{1, 0}, point{0, 1}, point{1, 1}}) {
            check_placed(frame, {4, 4}, [d](int x, int y) { return point{8 + 2 * x + d.x, 8 + 2 * y + d.y}; });
        }
        CHECK(lit_count(frame) == 64);
    }

    TEST_CASE("a flip mirrors the picture, and its top-left with it") {
        test::test_application app("draw_picture flip");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        SUBCASE("horizontal: the picture lies to the left of the point") {
            const image frame = drawn([&] { draw_picture(point{16, 8}, picture, {.flip = flip_mode::horizontal}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{15 - x, 8 + y}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("vertical: above the point") {
            const image frame = drawn([&] { draw_picture(point{8, 16}, picture, {.flip = flip_mode::vertical}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{8 + x, 15 - y}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("both") {
            const image frame = drawn([&] {
                draw_picture(point{16, 16}, picture, {.flip = flip_mode::horizontal | flip_mode::vertical});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{15 - x, 15 - y}; });
        }
        SUBCASE("diagonal swaps the axes (Tiled)") {
            // Only where it lands: see "the software renderer" at the top of this file.
            const atlas wide_atlas = make_picture({4, 2});
            const atlas_address wide = wide_atlas.address(0);
            const image frame = drawn([&] { draw_picture(point{8, 8}, wide, {.flip = flip_mode::diagonal}); });
            CHECK(lit_box(frame, rect{8, 8, 2, 4}));
        }
    }

    TEST_CASE("rotation turns clockwise about the top-left") {
        test::test_application app("draw_picture rotation");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        SUBCASE("90") {
            const image frame = drawn([&] { draw_picture(point{16, 16}, picture, {.rotation_degrees = 90.0f}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{15 - y, 16 + x}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("180") {
            const image frame = drawn([&] { draw_picture(point{16, 16}, picture, {.rotation_degrees = 180.0f}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{15 - x, 15 - y}; });
        }
        SUBCASE("0 draws exactly as no rotation") {
            const image none = drawn([&] { draw_picture(point{8, 8}, picture); });
            const image zero = drawn([&] { draw_picture(point{8, 8}, picture, {.rotation_degrees = 0.0f}); });
            CHECK(same_frames(none, zero));
        }
    }

    TEST_CASE("the pivot holds the picture: on the point, and scale, rotation and flip work about it") {
        test::test_application app("draw_picture pivot");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        SUBCASE("the named anchors are fractions of the picture") {
            static_assert(anchor::top_left == anchor::fraction(0.0f, 0.0f));
            static_assert(anchor::centre == anchor::fraction(0.5f, 0.5f));
            static_assert(anchor::bottom_centre == anchor::fraction(0.5f, 1.0f));
            static_assert(anchor::pixel(1.0f, 3.0f).units() == anchor::unit::pixel);
        }
        SUBCASE("unset, it is the top-left") {
            const image unset = drawn([&] { draw_picture(point{8, 8}, picture, {.rotation_degrees = 30.0f}); });
            const image top_left = drawn([&] {
                draw_picture(point{8, 8}, picture, {.pivot = anchor::top_left, .rotation_degrees = 30.0f});
            });
            CHECK(same_frames(unset, top_left));
        }
        SUBCASE("a fraction: the picture's centre lands on the point") {
            const image frame = drawn([&] { draw_picture(point{16, 16}, picture, {.pivot = anchor::centre}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{14 + x, 14 + y}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("pixels: that point of the picture lands on the point") {
            const image frame = drawn([&] {
                draw_picture(point{16, 16}, picture, {.pivot = anchor::pixel(1.0f, 3.0f)});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{15 + x, 13 + y}; });
        }
        SUBCASE("scale grows the picture about it") {
            const image frame = drawn([&] {
                draw_picture(point{16, 16}, picture, {.pivot = anchor::centre, .scale = 2.0f});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{12 + 2 * x, 12 + 2 * y}; });
            CHECK(lit_count(frame) == 64);
        }
        SUBCASE("rotation turns the picture about it") {
            const image frame = drawn([&] {
                draw_picture(point{16, 16}, picture, {.pivot = anchor::centre, .rotation_degrees = 90.0f});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{17 - y, 14 + x}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("a flip carries it along, as a point of the picture") {
            const image off_centre = drawn([&] {
                draw_picture(point{16, 16}, picture,
                             {.pivot = anchor::pixel(1.0f, 0.0f), .flip = flip_mode::horizontal});
            });
            check_placed(off_centre, {4, 4}, [](int x, int y) { return point{16 - x, 16 + y}; });

            const image centred = drawn([&] {
                draw_picture(point{16, 16}, picture, {.pivot = anchor::centre, .flip = flip_mode::horizontal});
            });
            check_placed(centred, {4, 4}, [](int x, int y) { return point{17 - x, 14 + y}; });
        }
        SUBCASE("off the picture: the picture orbits it") {
            const anchor beside = anchor::pixel(-4.0f, 0.0f);
            const image still = drawn([&] { draw_picture(point{16, 16}, picture, {.pivot = beside}); });
            check_placed(still, {4, 4}, [](int x, int y) { return point{20 + x, 16 + y}; });

            const image turned = drawn([&] {
                draw_picture(point{16, 16}, picture, {.pivot = beside, .rotation_degrees = 90.0f});
            });
            check_placed(turned, {4, 4}, [](int x, int y) { return point{15 - y, 20 + x}; });
        }
        SUBCASE("a diagonal flip carries it too, also off the picture") {
            // Only where it lands: see "the software renderer" at the top of this file.
            const atlas wide_atlas = make_picture({4, 2});
            const atlas_address wide = wide_atlas.address(0);
            const image corner = drawn([&] {
                draw_picture(point{16, 16}, wide, {.pivot = anchor::top_right, .flip = flip_mode::diagonal});
            }); // the top-right becomes the bottom-left of the 2x4 result
            CHECK(lit_box(corner, rect{16, 12, 2, 4}));

            const image beside = drawn([&] {
                draw_picture(point{16, 16}, wide, {.pivot = anchor::pixel(-4.0f, 0.0f), .flip = flip_mode::diagonal});
            }); // 4 pixels left of the picture becomes 4 pixels above it
            CHECK(lit_box(beside, rect{16, 20, 2, 4}));
        }
    }

    TEST_CASE("at a point, a picture lands where the sprite path puts a whole-picture visual") {
        test::test_application app("draw_picture and draw_sprite agree");
        image_atlas cpu = build_atlas(picture_image({4, 3}));
        sprite_sheet sheet(cpu.id());
        sheet.add_visual(sprite_visual{.texture_rect = {0, 0, 4, 3}}); // the whole picture
        const atlas uploaded = atlas::create(std::move(cpu), atlas_texture_format::rgba, texture_filter::nearest);
        const atlas_address picture = uploaded.address(0);
        const sprite_visual_ref visual = visual_ref(register_sprite_sheet(std::move(sheet)), 0);

        using f = flip_mode;
        const std::vector <sprite_draw_params> cases{
            {},
            {.scale = 2.0f},
            {.scale = 1.5f},
            {.flip = f::horizontal},
            {.flip = f::vertical},
            {.flip = f::horizontal | f::vertical},
            {.rotation_degrees = 90.0f},
            {.rotation_degrees = 33.0f},
            {.flip = f::horizontal, .rotation_degrees = 45.0f},
            {.flip = f::diagonal},
            {.flip = f::diagonal | f::horizontal},
            {.scale = 2.0f, .flip = f::diagonal | f::vertical, .rotation_degrees = 120.0f},
        };
        for (std::size_t i = 0; i < cases.size(); ++i) {
            CAPTURE(i);
            const auto& c = cases[i];
            const image as_sprite = drawn([&] { draw_sprite(point{16, 16}, visual, c); });
            const image as_picture = drawn([&] {
                draw_picture(point{16, 16}, picture,
                             {.scale = c.scale, .flip = c.flip, .rotation_degrees = c.rotation_degrees});
            });
            CHECK(lit_count(as_picture) > 0);
            CHECK(same_frames(as_sprite, as_picture));
        }

        for (const f flip : {f::none, f::horizontal, f::vertical, f::horizontal | f::vertical}) {
            CAPTURE(static_cast <int>(flip));
            const rect dst{4, 6, 12, 8};
            const image as_sprite = drawn([&] { draw_sprite(dst, visual, flip); });
            const image as_picture = drawn([&] { draw_picture(dst, picture, fit_mode::stretch, {.flip = flip}); });
            CHECK(same_frames(as_sprite, as_picture));
        }
    }

    TEST_CASE("tint multiplies colour and alpha for one call only") {
        test::test_application app("draw_picture tint");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);
        const color half_red{128, 255, 255, 255};
        const auto tinted = [&](int x, int y) {
            const color c = pixel_of(x, y);
            return color{static_cast <std::uint8_t>(c.r * 128 / 255), c.g, c.b, 255};
        };

        const image frame = drawn([&] {
            draw_picture(point{4, 4}, picture, {.tint = half_red});
            draw_picture(point{12, 4}, picture);                                      // untinted again
            draw_picture(point{20, 4}, picture, {.flip = flip_mode::diagonal, .tint = half_red});
        });
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(same_rgb(at(frame, 4 + x, 4 + y), tinted(x, y), 1));
                CHECK(same_rgb(at(frame, 12 + x, 4 + y), pixel_of(x, y)));
            }
            // The geometry path, on the diagonal, where the swap does not move a pixel.
            CHECK(same_rgb(at(frame, 20 + y, 4 + y), tinted(y, y), 1));
        }

        SUBCASE("alpha blends with what is below") {
            const image faded = drawn([&] { draw_picture(point{8, 8}, picture, {.tint = color{255, 255, 255, 128}}); });
            const color c = pixel_of(1, 1);
            CHECK(same_rgb(at(faded, 9, 9), color{static_cast <std::uint8_t>(c.r * 128 / 255),
                                                   static_cast <std::uint8_t>(c.g * 128 / 255),
                                                   static_cast <std::uint8_t>(c.b * 128 / 255), 255}, 2));
        }
    }

    TEST_CASE("tint on a premultiplied texture scales its colour as well as its alpha") {
        test::test_application app("tint premultiplied");
        auto source = texture::create(dim{4, 4}, texture_access::target); // a target is premultiplied
        REQUIRE(source.has_value());
        REQUIRE(source->alpha_mode() == alpha_mode::premultiplied);
        source->fill(colors::white);
        const color half{255, 255, 255, 128};

        // Over black, half of opaque white is grey 128; without scaling the colour it was white.
        const image frame = drawn([&] {
            draw_texture(*source, rect{4, 4, 4, 4}, {.tint = half});
            draw_texture_quad(*source, {render_pos{12, 4}, render_pos{16, 4}, render_pos{16, 8}, render_pos{12, 8}},
                              std::nullopt, half);
        });
        CHECK(same_rgb(at(frame, 5, 5), color{128, 128, 128, 255}, 2));
        CHECK(same_rgb(at(frame, 13, 5), color{128, 128, 128, 255}, 2));
    }

    TEST_CASE("a crop takes pixels off the picture and leaves the rest in place") {
        test::test_application app("draw_picture crop");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);

        SUBCASE("every edge") {
            const image frame = drawn([&] { draw_picture(point{8, 8}, picture, {.crop = {1, 1, 1, 1}}); });
            check_placed(frame, 1, 3, 1, 3, [](int x, int y) { return point{8 + x, 8 + y}; });
            CHECK(lit_count(frame) == 4);
        }
        SUBCASE("the picture's own left edge, under a horizontal flip") {
            const image frame = drawn([&] {
                draw_picture(point{16, 8}, picture, {.flip = flip_mode::horizontal, .crop = {.left = 1}});
            });
            check_placed(frame, 1, 4, 0, 4, [](int x, int y) { return point{15 - x, 8 + y}; });
            CHECK_FALSE(lit(frame, 15, 8));
            CHECK(lit_count(frame) == 12);
        }
        SUBCASE("scaled") {
            const image frame = drawn([&] { draw_picture(point{8, 8}, picture, {.scale = 2.0f, .crop = {.top = 1}}); });
            check_placed(frame, 0, 4, 1, 4, [](int x, int y) { return point{8 + 2 * x, 8 + 2 * y}; });
            CHECK_FALSE(lit(frame, 8, 9));
            CHECK(lit_count(frame) == 48);
        }
        SUBCASE("rotated") {
            const image frame = drawn([&] {
                draw_picture(point{16, 16}, picture, {.rotation_degrees = 90.0f, .crop = {.left = 1}});
            });
            check_placed(frame, 1, 4, 0, 4, [](int x, int y) { return point{15 - y, 16 + x}; });
            CHECK(lit_count(frame) == 12);
        }
        SUBCASE("under a diagonal flip") {
            // The picture's right column is cut: after the swap, its bottom row.
            const atlas wide_atlas = make_picture({4, 2});
            const atlas_address wide = wide_atlas.address(0);
            const image frame = drawn([&] {
                draw_picture(point{8, 8}, wide, {.flip = flip_mode::diagonal, .crop = {.right = 1}});
            });
            CHECK(lit_box(frame, rect{8, 8, 2, 3}));
        }
        SUBCASE("sliding in: crop, then move the point by the inset") {
            const image frame = drawn([&] { draw_picture(point{8 - 3, 8}, picture, {.crop = {.left = 3}}); });
            check_placed(frame, 3, 4, 0, 4, [](int x, int y) { return point{5 + x, 8 + y}; });
            CHECK(lit_count(frame) == 4);
        }
        SUBCASE("a crop that leaves nothing draws nothing") {
            constexpr int huge = std::numeric_limits <int>::max();
            const image frame = drawn([&] {
                draw_picture(point{8, 8}, picture, {.crop = {.left = 2, .right = 2}});
                draw_picture(point{8, 8}, picture, {.crop = {.left = huge, .right = huge}});
                draw_picture(rect{8, 8, 8, 8}, picture, fit_mode::stretch, {.crop = {.top = 4}});
            });
            CHECK(lit_count(frame) == 0);
        }
    }

    TEST_CASE("unset, the pivot is the picture's own, given when its atlas was built") {
        test::test_application app("draw_picture own pivot");
        const atlas centred_atlas = make_held_picture(anchor::centre);
        const atlas_address centred = centred_atlas.address(0);
        const atlas footed_atlas = make_held_picture(anchor::pixel(1.0f, 3.0f));
        const atlas_address footed = footed_atlas.address(0);

        SUBCASE("at a point, it lands on the point") {
            const image frame = drawn([&] { draw_picture(point{16, 16}, centred); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{14 + x, 14 + y}; });
            CHECK(lit_count(frame) == 16);
            const image by_pixel = drawn([&] { draw_picture(point{16, 16}, footed); });
            check_placed(by_pixel, {4, 4}, [](int x, int y) { return point{15 + x, 13 + y}; });
        }
        SUBCASE("scale, rotation and flip work about it, as about a pivot given to the call") {
            const quad_params turned{.scale = 2.0f, .flip = flip_mode::horizontal, .rotation_degrees = 90.0f};
            quad_params given = turned;
            given.pivot = anchor::centre;
            CHECK(same_frames(drawn([&] { draw_picture(point{16, 16}, centred, turned); }),
                              drawn([&] { draw_picture(point{16, 16}, centred, given); })));
        }
        SUBCASE("a pivot given to the call holds it instead") {
            const image frame = drawn([&] { draw_picture(point{16, 16}, centred, {.pivot = anchor::top_left}); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{16 + x, 16 + y}; });
        }
        SUBCASE("in a rectangle, rotation turns it about its own pivot") {
            const quad_params turned{.rotation_degrees = 90.0f};
            quad_params given = turned;
            given.pivot = anchor::centre;
            CHECK(same_frames(drawn([&] { draw_picture(rect{8, 8, 8, 8}, centred, fit_mode::stretch, turned); }),
                              drawn([&] { draw_picture(rect{8, 8, 8, 8}, centred, fit_mode::stretch, given); })));
            const atlas plain_atlas = make_picture();
            CHECK_FALSE(same_frames(
                drawn([&] { draw_picture(rect{8, 8, 8, 8}, centred, fit_mode::stretch, turned); }),
                drawn([&] { draw_picture(rect{8, 8, 8, 8}, plain_atlas.address(0), fit_mode::stretch, turned); })));
        }
    }

    TEST_CASE("fitted into a rectangle") {
        test::test_application app("draw_picture fitted");
        const atlas square_atlas = make_picture();
        const atlas_address square = square_atlas.address(0);
        const atlas wide_atlas = make_picture({4, 2});
        const atlas_address wide = wide_atlas.address(0);

        SUBCASE("stretch fills it") {
            const image frame = drawn([&] { draw_picture(rect{8, 8, 8, 4}, square); });
            for (const int d : {0, 1}) {
                check_placed(frame, {4, 4}, [d](int x, int y) { return point{8 + 2 * x + d, 8 + y}; });
            }
            CHECK(lit_count(frame) == 32);
        }
        SUBCASE("aspect keeps the proportions, centred across the free axis") {
            const image tall = drawn([&] { draw_picture(rect{0, 0, 16, 16}, wide, fit_mode::aspect); }); // 16x8 at y 4
            check_placed(tall, {4, 2}, [](int x, int y) { return point{4 * x + 1, 4 + 4 * y + 1}; });
            CHECK_FALSE(lit(tall, 0, 3));
            CHECK(lit(tall, 0, 4));
            CHECK(lit(tall, 15, 11));
            CHECK_FALSE(lit(tall, 15, 12));
            CHECK(lit_count(tall) == 128);

            const image narrow = drawn([&] { draw_picture(rect{0, 0, 4, 16}, wide, fit_mode::aspect); }); // 4x2 at y 7
            check_placed(narrow, {4, 2}, [](int x, int y) { return point{x, 7 + y}; });
            CHECK(lit_count(narrow) == 8);
        }
        SUBCASE("centre keeps its size, centred") {
            const image frame = drawn([&] { draw_picture(rect{8, 8, 8, 6}, square, fit_mode::centre); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{10 + x, 9 + y}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("centre overflows a smaller rectangle") {
            const image frame = drawn([&] { draw_picture(rect{8, 8, 2, 2}, square, fit_mode::centre); });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{7 + x, 7 + y}; });
            CHECK(lit_count(frame) == 16);
        }
        SUBCASE("a flip mirrors it inside its box") {
            const image frame = drawn([&] {
                draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch, {.flip = flip_mode::horizontal});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{11 - x, 8 + y}; });
        }
        SUBCASE("rotation turns it about its pivot, the top-left unless given") {
            const image by_default = drawn([&] {
                draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch, {.rotation_degrees = 90.0f});
            });
            check_placed(by_default, {4, 4}, [](int x, int y) { return point{7 - y, 8 + x}; });
            CHECK(lit_count(by_default) == 16);

            const image centred = drawn([&] {
                draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch,
                             {.pivot = anchor::centre, .rotation_degrees = 90.0f});
            });
            check_placed(centred, {4, 4}, [](int x, int y) { return point{11 - y, 8 + x}; });
            CHECK(lit_count(centred) == 16);
        }
        SUBCASE("scale grows it about its pivot, on top of the fit") {
            const image by_default = drawn([&] {
                draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch, {.scale = 2.0f});
            });
            check_placed(by_default, {4, 4}, [](int x, int y) { return point{8 + 2 * x, 8 + 2 * y}; });
            CHECK(lit_count(by_default) == 64);

            const image centred = drawn([&] {
                draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch, {.pivot = anchor::centre, .scale = 2.0f});
            });
            check_placed(centred, {4, 4}, [](int x, int y) { return point{6 + 2 * x, 6 + 2 * y}; });
            CHECK(lit_count(centred) == 64);
        }
        SUBCASE("a pivot in pixels is a point of the fitted picture") {
            // Fitted at twice its size, picture pixel (1, 1) is at (10, 10): half a turn about it.
            const image frame = drawn([&] {
                draw_picture(rect{8, 8, 8, 8}, square, fit_mode::stretch,
                             {.pivot = anchor::pixel(1.0f, 1.0f), .rotation_degrees = 180.0f});
            });
            check_placed(frame, {4, 4}, [](int x, int y) { return point{10 - 2 * x, 10 - 2 * y}; });
            CHECK(lit_box(frame, rect{4, 4, 8, 8}));
        }
        SUBCASE("a diagonal flip fits the picture with its axes swapped") {
            const image exact = drawn([&] {
                draw_picture(rect{0, 0, 2, 4}, wide, fit_mode::stretch, {.flip = flip_mode::diagonal});
            });
            CHECK(lit_box(exact, rect{0, 0, 2, 4}));

            const image kept = drawn([&] {
                draw_picture(rect{0, 0, 8, 8}, wide, fit_mode::aspect, {.flip = flip_mode::diagonal});
            }); // fitted as 2x4: 4x8 at x 2
            CHECK(lit_box(kept, rect{2, 0, 4, 8}));

            // Its corners and texture coordinates are the point form's.
            for (const insets crop : {insets{}, insets{.right = 1}, insets{.left = 1, .top = 1}}) {
                CAPTURE(crop.left);
                CAPTURE(crop.right);
                const image in_rect = drawn([&] {
                    draw_picture(rect{8, 8, 4, 4}, square, fit_mode::stretch, {.flip = flip_mode::diagonal, .crop = crop});
                });
                const image at_point = drawn([&] {
                    draw_picture(point{8, 8}, square, {.flip = flip_mode::diagonal, .crop = crop});
                });
                CHECK(same_frames(in_rect, at_point));
            }
        }
        SUBCASE("a crop leaves the rest in place") {
            const image frame = drawn([&] {
                draw_picture(rect{8, 8, 8, 8}, square, fit_mode::stretch, {.crop = {.left = 1}});
            });
            check_placed(frame, 1, 4, 0, 4, [](int x, int y) { return point{8 + 2 * x, 8 + 2 * y}; });
            CHECK_FALSE(lit(frame, 9, 8));
            CHECK(lit_count(frame) == 48);
        }
        SUBCASE("a rectangle with no area draws nothing") {
            const image frame = drawn([&] {
                draw_picture(rect{8, 8, 0, 4}, square);
                draw_picture(render_rect{8.0f, 8.0f, 4.0f, -1.0f}, square);
            });
            CHECK(lit_count(frame) == 0);
        }
    }

    TEST_CASE("what draw_picture refuses, and what it skips") {
        test::test_application app("draw_picture errors");
        const atlas picture_atlas = make_picture();
        const atlas_address picture = picture_atlas.address(0);
        const atlas_address none{atlas_id{}, 0};

        SUBCASE("an invalid address is no picture: nothing is drawn") {
            const image frame = drawn([&] {
                CHECK_NOTHROW(draw_picture(point{8, 8}, none));
                CHECK_NOTHROW(draw_picture(rect{8, 8, 4, 4}, none));
            });
            CHECK(lit_count(frame) == 0);
        }
        SUBCASE("an empty picture draws nothing, in an atlas of pages or of none") {
            image_bank only_empty;
            only_empty.entries.push_back({image{}, 0});
            const atlas no_pages = atlas::create(build_atlas(only_empty));
            image_bank mixed;
            mixed.entries.push_back({picture_image({2, 2}), 0});
            mixed.entries.push_back({image{}, 1});
            const atlas paged = atlas::create(build_atlas(mixed), atlas_texture_format::rgba, texture_filter::nearest);
            const image frame = drawn([&] {
                for (const atlas_address& a : {no_pages.address(0), paged.address(1)}) {
                    CHECK_NOTHROW(draw_picture(point{8, 8}, a));
                    CHECK_NOTHROW(draw_picture(point{8, 8}, a, {.scale = 3.0f, .flip = flip_mode::diagonal,
                                                                 .rotation_degrees = 30.0f}));
                    CHECK_NOTHROW(draw_picture(rect{8, 8, 4, 4}, a));
                    CHECK_NOTHROW(draw_picture(rect{8, 8, 4, 4}, a, fit_mode::aspect));
                    CHECK_NOTHROW(draw_picture(rect{8, 8, 4, 4}, a, fit_mode::centre));
                }
            });
            CHECK(lit_count(frame) == 0);
            // Its arguments are still checked.
            CHECK_THROWS_WITH(draw_picture(point{8, 8}, no_pages.address(0), {.scale = 0.0f}),
                              doctest::Contains("scale"));
        }
        SUBCASE("an atlas that is not registered, or an index out of range, fails") {
            const image_atlas unregistered = build_atlas(picture_image({2, 2}));
            CHECK_THROWS(draw_picture(point{8, 8}, unregistered.address(0)));
            CHECK_THROWS(draw_picture(rect{8, 8, 4, 4}, unregistered.address(0)));
            CHECK_THROWS(draw_picture(point{8, 8}, atlas_address{picture.atlas, 1}));
        }
        SUBCASE("wrong arguments fail, also for an invalid address") {
            for (const atlas_address& a : {picture, none}) {
                CHECK_THROWS(draw_picture(point{8, 8}, a, {.scale = 0.0f}));
                CHECK_THROWS(draw_picture(point{8, 8}, a, {.scale = std::numeric_limits <float>::quiet_NaN()}));
                CHECK_THROWS(draw_picture(point{8, 8}, a,
                                          {.rotation_degrees = std::numeric_limits <float>::infinity()}));
                CHECK_THROWS(draw_picture(point{8, 8}, a, {.crop = {.left = -1}}));
                CHECK_THROWS(draw_picture(rect{8, 8, 4, 4}, a, fit_mode::stretch, {.scale = 0.0f}));
                CHECK_THROWS(draw_picture(point{8, 8}, a,
                                          {.pivot = anchor::pixel(std::numeric_limits <float>::quiet_NaN(), 0.0f)}));
                CHECK_THROWS(draw_picture(rect{8, 8, 4, 4}, a, fit_mode::stretch,
                                          {.pivot = anchor::fraction(0.0f, std::numeric_limits <float>::infinity())}));
                CHECK_THROWS(draw_picture(rect{8, 8, 4, 4}, a, fit_mode::stretch, {.crop = {.bottom = -1}}));
                CHECK_THROWS(draw_picture(rect{8, 8, 4, 4}, a, static_cast <fit_mode>(7)));
            }
        }
        SUBCASE("with no scene current it fails") {
            app.leave_scene();
            CHECK_THROWS_WITH(draw_picture(point{8, 8}, picture), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_picture(rect{8, 8, 4, 4}, none), doctest::Contains("no scene current"));
        }
    }
}
