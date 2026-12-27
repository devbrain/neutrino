//
// Tests for neutrino::texture and the texture draw API.
//
// Every texture is drawn into, or read back from, a TARGET texture -- never the window, whose
// contents are undefined after present. Reading back is itself part of the API under test
// (texture::to_image).
//
#include <doctest/doctest.h>

#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    // RGBA8888 packs as 0xRRGGBBAA.
    constexpr std::uint32_t red_px = 0xFF0000FFu;
    constexpr std::uint32_t blue_px = 0x0000FFFFu;

    [[nodiscard]] color pixel_at(const image& img, int x, int y) {
        const auto c = img.get_pixel(x, y);
        REQUIRE(c.has_value());
        return *c;
    }

    [[nodiscard]] bool same_rgb(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    [[nodiscard]] texture make_target(int w, int h) {
        auto t = texture::create(dim{w, h}, texture_access::target);
        REQUIRE(t.has_value());
        return std::move(*t);
    }

    // A 2x1 streaming texture: left pixel red, right pixel blue.
    [[nodiscard]] texture make_red_blue() {
        auto t = texture::create(dim{2, 1}, texture_access::streaming);
        REQUIRE(t.has_value());
        const std::array <std::uint32_t, 2> px{red_px, blue_px};
        t->update(px);
        return std::move(*t);
    }

    // Brace-init pin: a braced destination keeps selecting the integer-rect overload.
    [[maybe_unused]] void brace_init_selects_integer_rect(const texture& t) {
        draw_texture(t, {0, 0, 4, 4});
        draw_texture(t, render_rect{0.5f, 0.5f, 4.0f, 4.0f});
    }
}

TEST_SUITE("neutrino::video::texture") {
    TEST_CASE("create reports size and access, and rejects degenerate sizes") {
        test::test_application app("texture create");
        auto t = texture::create(dim{8, 4}, texture_access::target);
        REQUIRE(t.has_value());
        CHECK(t->size() == dim{8, 4});
        CHECK(t->access() == texture_access::target);
        CHECK_FALSE(texture::create(dim{0, 4}, texture_access::target).has_value());
    }

    TEST_CASE("compose draws into a target; to_image reads it back") {
        test::test_application app("texture compose");
        auto t = make_target(4, 4);
        t.compose([] { draw_rect_fill(rect{0, 0, 2, 4}, colors::red); }, colors::blue);
        const image img = t.to_image();
        CHECK(same_rgb(pixel_at(img, 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(img, 3, 0), colors::blue));
    }

    TEST_CASE("to_image reads all of a target's pixels under any logical presentation, which it keeps") {
        test::test_application app("texture readback under a presentation");
        // Blue, with a red pixel at two corners: in the bars of a 16 × 8 letterbox; past
        // nothing for an overscan, whose render area reaches past them; the same for an
        // integer scale of 64 × 64 units, shown at 1:1.
        auto t = make_target(32, 32);
        t.compose([] {
            draw_rect_fill(rect{0, 0, 1, 1}, colors::red);
            draw_rect_fill(rect{31, 31, 1, 1}, colors::red);
        }, colors::blue);
        using presentation = sdlpp::logical_presentation;
        for (const auto& [mode, units] : {std::pair{presentation::letterbox, dim{16, 8}},
                                          std::pair{presentation::overscan, dim{16, 8}},
                                          std::pair{presentation::integer_scale, dim{64, 64}}}) {
            CAPTURE(static_cast <int>(mode));
            {
                auto bound = t.bind();
                REQUIRE(get_renderer().set_logical_presentation(units.width, units.height, mode));
            }
            const image img = t.to_image();
            CHECK(img.width() == 32);
            CHECK(img.height() == 32);
            CHECK(same_rgb(pixel_at(img, 0, 0), colors::red));
            CHECK(same_rgb(pixel_at(img, 31, 31), colors::red));
            CHECK(same_rgb(pixel_at(img, 16, 16), colors::blue));
            auto bound = t.bind();
            const auto kept = get_renderer().get_logical_presentation();
            REQUIRE(kept.has_value());
            CHECK(kept->mode == mode);
            CHECK(kept->width == units.width);
            CHECK(kept->height == units.height);
            REQUIRE(get_renderer().set_logical_presentation(0, 0, presentation::disabled));
        }
    }

    TEST_CASE("composing with no clear colour keeps the existing contents") {
        test::test_application app("texture persistent compose");
        auto t = make_target(4, 4);
        t.compose([] { draw_rect_fill(rect{0, 0, 2, 4}, colors::red); }, colors::blue);
        t.compose([] { draw_rect_fill(rect{2, 0, 2, 4}, colors::lime_green); }, std::nullopt);
        const image img = t.to_image();
        CHECK(same_rgb(pixel_at(img, 0, 0), colors::red));  // survived the second compose
        CHECK(same_rgb(pixel_at(img, 3, 0), colors::lime_green));
    }

    TEST_CASE("a clear colour is held premultiplied in a premultiplied target, as it is in a straight one") {
        test::test_application app("texture clear colour");
        const color translucent{0, 0, 200, 51}; // 20 % alpha: held premultiplied, its blue is 40
        auto t = make_target(2, 2);
        REQUIRE(t.alpha_mode() == alpha_mode::premultiplied);
        t.fill(translucent);
        CHECK(pixel_at(t.to_image(), 1, 1) == translucent); // read back as straight colour
        t.fill(colors::red);
        {
            const auto bound = t.bind(translucent);
        }
        CHECK(pixel_at(t.to_image(), 0, 0) == translucent);
        t.set_alpha_mode(alpha_mode::straight);
        t.fill(translucent);
        CHECK(pixel_at(t.to_image(), 0, 0) == translucent); // held as it is, read back so
    }

    TEST_CASE("WITH_TARGET draws into the texture for its block, then into the previous target") {
        test::test_application app("texture bind block");
        auto outer = make_target(4, 4);
        auto inner = make_target(4, 4);
        WITH_TARGET(outer, colors::black) {
            WITH_TARGET(inner, colors::black) {
                draw_rect_fill(rect{0, 0, 4, 4}, colors::red); // lands in inner
            }
            draw_rect_fill(rect{0, 0, 1, 1}, colors::blue);    // back in outer
        }
        CHECK(same_rgb(pixel_at(inner.to_image(), 0, 0), colors::red));
        const image o = outer.to_image();
        CHECK(same_rgb(pixel_at(o, 0, 0), colors::blue));
        CHECK(same_rgb(pixel_at(o, 3, 3), colors::black));

        WITH_TARGET(inner) {                                   // no colour: the contents are kept
            draw_rect_fill(rect{0, 0, 1, 1}, colors::blue);
        }
        const image i = inner.to_image();
        CHECK(same_rgb(pixel_at(i, 0, 0), colors::blue));
        CHECK(same_rgb(pixel_at(i, 3, 3), colors::red));
    }

    TEST_CASE("a moved-from or ended scope does not restore twice") {
        test::test_application app("texture scope move");
        auto t = make_target(2, 2);
        std::optional <renderer_target_scope> held;
        held.emplace(t.bind(colors::black));
        renderer_target_scope moved = std::move(*held);
        held.reset();                                           // moved-from: no restore
        draw_rect_fill(rect{0, 0, 2, 2}, colors::red);          // still drawing into t
        moved.end();
        moved.end();                                            // idempotent
        CHECK(same_rgb(pixel_at(t.to_image(), 1, 1), colors::red));
    }

    TEST_CASE("a scope assigned the one begun inside it takes over its target") {
        test::test_application app("texture scope hand over");
        auto below = make_target(2, 2);
        auto first = make_target(2, 2);
        auto second = make_target(2, 2);
        first.fill(colors::black);
        second.fill(colors::black);
        {
            const renderer_target_scope outer = below.bind(colors::black);
            renderer_target_scope s = first.bind();
            s = second.bind();
            draw_point(0, 0, colors::red);                      // on second
            s.end();
            draw_point(1, 1, colors::blue);                     // on below: what was bound before s
            renderer_target_scope again = first.bind();
            renderer_target_scope inside = second.bind();
            inside = std::move(again);                          // begun before it: inside ends first
            draw_point(1, 0, colors::green);                    // on first
        }
        CHECK(same_rgb(pixel_at(second.to_image(), 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(first.to_image(), 0, 0), colors::black));
        CHECK(same_rgb(pixel_at(below.to_image(), 1, 1), colors::blue));
        CHECK(same_rgb(pixel_at(below.to_image(), 0, 0), colors::black));
        CHECK(same_rgb(pixel_at(first.to_image(), 1, 0), colors::green));
        CHECK(same_rgb(pixel_at(second.to_image(), 1, 0), colors::black));
    }

    TEST_CASE("streaming textures upload through update() and lock()") {
        test::test_application app("texture streaming");
        auto src = make_red_blue();
        auto out = make_target(2, 1);
        out.compose([&] { draw_texture(src); }, colors::black);
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::red));
        CHECK(same_rgb(pixel_at(out.to_image(), 1, 0), colors::blue));

        {
            auto px = src.lock();
            REQUIRE(px.width() == 2);
            px.row(0)[0] = blue_px;
            px.row(0)[1] = red_px;
        }                                                       // uploaded here
        out.compose([&] { draw_texture(src); }, colors::black);
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::blue));
        CHECK(same_rgb(pixel_at(out.to_image(), 1, 0), colors::red));
    }

    TEST_CASE("from_image uploads an image as a fixed texture") {
        test::test_application app("texture from_image");
        auto img = image::create_rgb(3, 2, pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        REQUIRE(img->fill(colors::lime_green).has_value());
        auto t = texture::from_image(*img);
        REQUIRE(t.has_value());
        CHECK(t->size() == dim{3, 2});
        CHECK(t->access() == texture_access::fixed);
        auto out = make_target(3, 2);
        out.compose([&] { draw_texture(*t); }, colors::black);
        CHECK(same_rgb(pixel_at(out.to_image(), 2, 1), colors::lime_green));
    }

    TEST_CASE("operations for the wrong access mode are rejected") {
        test::test_application app("texture access misuse");
        auto target = make_target(2, 1);
        auto stream = make_red_blue();
        const std::array <std::uint32_t, 2> px{red_px, red_px};
        CHECK_THROWS(target.update(px));
        CHECK_THROWS((void) target.lock());
        CHECK_THROWS((void) stream.bind());
        CHECK_THROWS((void) stream.to_image());
        const std::array <std::uint32_t, 1> wrong_size{red_px};
        CHECK_THROWS(stream.update(wrong_size));
        CHECK_THROWS((void) texture::create(dim{2, 2}, texture_access::streaming, pixel_format::RGB24));
    }

    TEST_CASE("draw_texture honours src, flip and tint") {
        test::test_application app("texture draw params");
        auto src = make_red_blue();
        auto out = make_target(2, 1);

        out.compose([&] { draw_texture(src, rect{0, 0, 2, 1}, {.flip = flip_mode::horizontal}); },
                    colors::black);
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::blue));
        CHECK(same_rgb(pixel_at(out.to_image(), 1, 0), colors::red));

        out.compose([&] { draw_texture(src, rect{0, 0, 2, 1}, {.src = rect{1, 0, 1, 1}}); }, colors::black);
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::blue)); // the right half, stretched
        CHECK(same_rgb(pixel_at(out.to_image(), 1, 0), colors::blue));

        out.compose([&] { draw_texture(src, rect{0, 0, 2, 1}, {.tint = colors::black}); }, colors::white);
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::black)); // colour-modulated to black

        out.compose([&] { draw_texture(src); }, colors::black);       // tint did not stick
        CHECK(same_rgb(pixel_at(out.to_image(), 0, 0), colors::red));

        CHECK_THROWS(draw_texture(src, rect{0, 0, 2, 1}, {.flip = flip_mode::diagonal}));
    }

    TEST_CASE("draw_texture turns about its pivot, measured from the destination's corner") {
        test::test_application app("texture draw pivot");
        auto src = make_red_blue();
        auto out = make_target(6, 6);
        const auto turned = [&](std::optional <render_delta> pivot) {
            out.compose([&] {
                draw_texture(src, rect{2, 2, 2, 1}, {.rotation_degrees = 90.0f, .pivot = pivot});
            }, colors::black);
            return out.to_image();
        };
        // About the corner (2, 2): red lands on (1, 2), blue below it on (1, 3).
        const image corner = turned(render_delta{0.0f, 0.0f});
        CHECK(same_rgb(pixel_at(corner, 1, 2), colors::red));
        CHECK(same_rgb(pixel_at(corner, 1, 3), colors::blue));
        CHECK(same_rgb(pixel_at(corner, 2, 2), colors::black));
        // Half a unit in, about (2.5, 2.5): a column to the right.
        const image half = turned(render_delta{0.5f, 0.5f});
        CHECK(same_rgb(pixel_at(half, 2, 2), colors::red));
        CHECK(same_rgb(pixel_at(half, 2, 3), colors::blue));
        CHECK(same_rgb(pixel_at(half, 1, 2), colors::black));
        // Unset is the destination's centre.
        const image centre = turned(render_delta{1.0f, 0.5f});
        const image unset = turned(std::nullopt);
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 6; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(same_rgb(pixel_at(unset, x, y), pixel_at(centre, x, y)));
            }
        }
        CHECK_FALSE(same_rgb(pixel_at(unset, 1, 2), colors::red));
    }

    TEST_CASE("draw_texture_quad maps the texture onto arbitrary corners") {
        test::test_application app("texture quad");
        auto src = make_red_blue();
        auto out = make_target(4, 2);
        // Corners in TL, TR, BR, BL order, mirrored horizontally: blue ends up on the left.
        out.compose([&] {
            draw_texture_quad(src, {render_pos{4.0f, 0.0f}, render_pos{0.0f, 0.0f},
                                    render_pos{0.0f, 2.0f}, render_pos{4.0f, 2.0f}});
        }, colors::black);
        const image img = out.to_image();
        CHECK(same_rgb(pixel_at(img, 0, 1), colors::blue));
        CHECK(same_rgb(pixel_at(img, 3, 1), colors::red));
    }

    TEST_CASE("a texture cannot be drawn into itself (painter.md §2.15)") {
        test::test_application app("texture self draw");
        auto out = make_target(4, 4);
        auto other = make_target(4, 4);
        const std::array <render_pos, 4> corners{render_pos{0.0f, 0.0f}, render_pos{4.0f, 0.0f},
                                                 render_pos{4.0f, 4.0f}, render_pos{0.0f, 4.0f}};
        out.compose([&] {
            CHECK_THROWS_WITH(draw_texture(out), doctest::Contains("draw_texture cannot draw a texture into itself"));
            CHECK_THROWS_WITH(draw_texture(out, rect{0, 0, 2, 2}), doctest::Contains("into itself"));
            CHECK_THROWS_WITH(draw_texture(out, render_rect{0.0f, 0.0f, 2.0f, 2.0f}), doctest::Contains("into itself"));
            CHECK_THROWS_WITH(draw_texture_quad(out, corners),
                              doctest::Contains("draw_texture_quad cannot draw a texture into itself"));
            CHECK_NOTHROW(draw_texture(other));
            CHECK_NOTHROW(draw_texture_quad(other, corners));
        }, colors::black);
        // Once its compose has ended, it is a source like any other.
        other.compose([&] {
            CHECK_NOTHROW(draw_texture(out));
            CHECK_NOTHROW(draw_texture_quad(out, corners));
        }, colors::black);

        SUBCASE("with no scene current, the scene is what fails first") {
            app.leave_scene();
            const auto bound = out.bind(colors::black);
            CHECK_THROWS_WITH(draw_texture(out), doctest::Contains("no scene current"));
            CHECK_THROWS_WITH(draw_texture_quad(out, corners), doctest::Contains("no scene current"));
        }
    }

    TEST_CASE("adopt wraps a raw texture without applying engine defaults") {
        test::test_application app("texture adopt");
        auto raw = sdlpp::texture::create(get_renderer(), pixel_format::RGBA8888, sdlpp::texture_access::target, 5, 3);
        REQUIRE(raw.has_value());
        // Neither SDL's default filter (linear) nor the engine's (nearest)
        REQUIRE(raw->set_scale_mode(sdlpp::scale_mode::pixelart).has_value());
        const auto t = texture::adopt(std::move(*raw));
        CHECK(t.size() == dim{5, 3});
        CHECK(t.access() == texture_access::target);
        const auto mode = t.native().get_scale_mode();
        REQUIRE(mode.has_value());
        CHECK(*mode == sdlpp::scale_mode::pixelart); // kept: adopt sets no filter
    }

    TEST_CASE("adopt rejects a texture created on another renderer") {
        test::test_application app("texture adopt foreign");
        auto surf = sdlpp::surface::create_rgb(4, 4, pixel_format::RGBA8888);
        REQUIRE(surf.has_value());
        auto other = sdlpp::renderer::create_software(surf->get());
        REQUIRE(other.has_value());
        auto raw = sdlpp::texture::create(*other, pixel_format::RGBA8888, sdlpp::texture_access::target, 4, 4);
        REQUIRE(raw.has_value());
        CHECK_THROWS_WITH((void) texture::adopt(std::move(*raw)),
                          doctest::Contains("another renderer"));
    }

    TEST_CASE("adopt reads the access the texture was created with") {
        test::test_application app("texture adopt access");
        const std::array cases{
            std::pair{sdlpp::texture_access::static_access, texture_access::fixed},
            std::pair{sdlpp::texture_access::streaming, texture_access::streaming},
            std::pair{sdlpp::texture_access::target, texture_access::target},
        };
        for (const auto& [raw_access, access] : cases) {
            auto raw = sdlpp::texture::create(get_renderer(), pixel_format::RGBA8888, raw_access, 4, 4);
            REQUIRE(raw.has_value());
            CHECK(texture::adopt(std::move(*raw)).access() == access);
        }
    }
}
