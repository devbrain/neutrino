//
// draw_text and render_text (font_plan.md FM3): the glyphs land where the layout puts them, the
// point holds the text by its left edge, centre or right edge, a box wraps it, the colour tints
// it (also at the edges linear filtering makes, FM1), and both return the layout box.
// render_text gives the pixels draw_text gives on a target cleared alike. Pixels are read back
// from an offscreen target. text_mask gives the bits of the pixels the text covers, in its
// layout box.
//
// This file includes draw_text.hh (and with it text_layout.hh) before draw_picture.hh on
// purpose: the text function fit() once hid draw_picture's enum, then named fit (R53).
//
#include <doctest/doctest.h>

#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/glyph_atlas.hh>
#include <neutrino/video/text/glyph_mapping.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"

#include <onyx_font/bios_font.hh>

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace neutrino;

namespace {
    constexpr int target_w = 96;
    constexpr int target_h = 32;
    constexpr color backdrop{30, 40, 50, 255};

    // A target to draw into, cleared to @p clear; frame() reads it back.
    class target {
        public:
            explicit target(const color& clear = backdrop)
                : m_texture(make()), m_scope(m_texture.bind(clear)) {
            }

            [[nodiscard]] image frame() const {
                return get_renderer().read_pixels().value();
            }

        private:
            [[nodiscard]] static texture make() {
                auto t = texture::create(dim{target_w, target_h}, texture_access::target);
                REQUIRE(t.has_value());
                return std::move(*t);
            }

            texture m_texture;
            renderer_target_scope m_scope; // after m_texture: unbinds before it is destroyed
    };

    // What @p draw leaves on a fresh target cleared to @p clear.
    image drawn(const std::function <void()>& draw, const color& clear = backdrop) {
        const target t(clear);
        draw();
        return t.frame();
    }

    // What @p render leaves on a CPU image of the target's size, cleared to the backdrop.
    image rendered(const std::function <void(image&)>& render) {
        auto img = image::create_rgb(target_w, target_h, pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        REQUIRE(img->fill(backdrop).has_value());
        render(*img);
        return std::move(*img);
    }

    color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    bool same(const color& a, const color& b, int tolerance = 0) {
        const auto near = [&](std::uint8_t p, std::uint8_t q) { return std::abs(int{p} - int{q}) <= tolerance; };
        return near(a.r, b.r) && near(a.g, b.g) && near(a.b, b.b);
    }

    bool lit(const image& frame, int x, int y) {
        return !same(at(frame, x, y), backdrop);
    }

    // Every pixel of @p a equals the same pixel of @p b, alpha included.
    void check_same_frames(const image& a, const image& b) {
        int differing = 0;
        for (int y = 0; y < target_h; ++y) {
            for (int x = 0; x < target_w; ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    if (differing++ < 5) {
                        MESSAGE("(" << x << ", " << y << "): " << int{p.r} << "," << int{p.g} << "," << int{p.b} << ","
                                << int{p.a} << " vs " << int{q.r} << "," << int{q.g} << "," << int{q.b} << ","
                                << int{q.a});
                    }
                }
            }
        }
        CHECK(differing == 0);
    }

    // The pixels the per-pixel loop KE used to draw lights: BIOS 8x8 glyphs 8 apart, the text's
    // top-left at (x, y), each glyph pixel @p scale x @p scale.
    std::vector <bool> bios_reference(std::string_view text, int x, int y, int scale = 1) {
        std::vector <bool> out(static_cast <std::size_t>(target_w * target_h), false);
        const auto& font = onyx_font::bios_font_8x8();
        int pen = x;
        for (const char ch : text) {
            const auto g = font.get_glyph(static_cast <std::uint8_t>(ch));
            for (int gy = 0; gy < g.height(); ++gy) {
                for (int gx = 0; gx < g.width(); ++gx) {
                    if (!g.pixel(static_cast <std::uint16_t>(gx), static_cast <std::uint16_t>(gy))) {
                        continue;
                    }
                    for (int sy = 0; sy < scale; ++sy) {
                        for (int sx = 0; sx < scale; ++sx) {
                            const int px = pen + gx * scale + sx;
                            const int py = y + gy * scale + sy;
                            if (px >= 0 && px < target_w && py >= 0 && py < target_h) {
                                out[static_cast <std::size_t>(py * target_w + px)] = true;
                            }
                        }
                    }
                }
            }
            pen += 8 * scale;
        }
        return out;
    }

    // Exactly the reference's pixels are lit, each in @p c.
    void check_lit_as(const image& frame, const std::vector <bool>& reference, const color& c) {
        int wrong = 0;
        for (int y = 0; y < target_h; ++y) {
            for (int x = 0; x < target_w; ++x) {
                const bool want = reference[static_cast <std::size_t>(y * target_w + x)];
                const bool ok = want ? same(at(frame, x, y), c) : !lit(frame, x, y);
                if (!ok && wrong++ < 5) {
                    MESSAGE("pixel (" << x << ", " << y << ") should " << (want ? "" : "not ") << "be lit");
                }
            }
        }
        CHECK(wrong == 0);
    }

    font_id bios() {
        return register_font(bios_font::cga_8x8, atlas_texture_format::automatic, texture_filter::nearest);
    }

    // RGBA glyphs: 'A' is a 3x3 block of sand with a translucent corner, 4 px apart.
    constexpr color sand{200, 200, 100, 255};
    constexpr color sand_shade{100, 160, 40, 128};

    font_id coloured() {
        glyph_atlas_builder <glyph_atlas_format::rgba> b({.line_height = 4, .baseline = 3, .space_advance = 4});
        b.start_glyph(U'A', {.advance = 4});
        for (int y = -3; y < 0; ++y) {
            for (int x = 0; x < 3; ++x) {
                b.put(x, y, x == 2 && y == -1 ? sand_shade : sand);
            }
        }
        b.end_glyph();
        return register_font(std::move(b).build(), atlas_texture_format::automatic, texture_filter::nearest);
    }

    // Indexed glyphs with index 0 transparent: 'O' is a 4x4 ring of colour 1, hollow.
    font_id indexed() {
        const std::vector <std::uint8_t> rgb{0, 0, 0, 250, 120, 20};
        const palette pal = load_palette(rgb, palette_encoding::rgb8);
        glyph_atlas_builder <glyph_atlas_format::indexed> b({.line_height = 4, .baseline = 4, .space_advance = 5},
                                                             pal, std::uint8_t{0});
        b.start_glyph(U'O', {.advance = 5});
        for (int y = -4; y < 0; ++y) {
            for (int x = 0; x < 4; ++x) {
                const bool edge = x == 0 || x == 3 || y == -4 || y == -1;
                b.put(x, y, static_cast <std::uint8_t>(edge ? 1 : 0));
            }
        }
        b.end_glyph();
        return register_font(std::move(b).build(), atlas_texture_format::automatic, texture_filter::nearest);
    }
}

TEST_SUITE("neutrino::video::draw_text") {
    TEST_CASE("at a point, the glyphs land where KE's per-pixel BIOS loop put them") {
        neutrino::test::test_application app("draw_text bios");
        const font_id f = bios();
        const image frame = drawn([&] { draw_text(point{3, 5}, "Ag!{x", f); });
        check_lit_as(frame, bios_reference("Ag!{x", 3, 5), colors::white);
        unregister_font(f);
    }

    TEST_CASE("the point holds the text by its left edge, centre or right edge") {
        neutrino::test::test_application app("draw_text align");
        const font_id f = bios();
        const image left = drawn([&] { CHECK(draw_text(point{28, 2}, "ABC", f) == rect{28, 2, 24, 8}); });
        const image centre = drawn([&] {
            CHECK(draw_text(point{40, 2}, "ABC", f, {.align = text_align::center}) == rect{28, 2, 24, 8});
        });
        const image right = drawn([&] {
            CHECK(draw_text(point{52, 2}, "ABC", f, {.align = text_align::right}) == rect{28, 2, 24, 8});
        });
        check_same_frames(left, centre);
        check_same_frames(left, right);

        SUBCASE("lines are aligned within the widest, so each centred line is centred on the point") {
            const image block = drawn([&] {
                CHECK(draw_text(point{40, 0}, "A\nBBB", f, {.align = text_align::center}) == rect{28, 0, 24, 16});
            });
            const image lines = drawn([&] {
                draw_text(point{40, 0}, "A", f, {.align = text_align::center});
                draw_text(point{40, 8}, "BBB", f, {.align = text_align::center});
            });
            check_same_frames(block, lines);
        }
        unregister_font(f);
    }

    TEST_CASE("in a box, the text is wrapped to its width and each line aligned within it") {
        neutrino::test::test_application app("draw_text box");
        const font_id f = bios();
        const rect box{4, 0, 40, 8};
        // "AB CD" is exactly 40 wide; "EF" goes on the next line, below the box: drawn anyway.
        const image wrapped = drawn([&] { CHECK(draw_text(box, "AB CD EF", f) == rect{4, 0, 40, 16}); });
        const image by_lines = drawn([&] {
            draw_text(point{4, 0}, "AB CD", f);
            draw_text(point{4, 8}, "EF", f);
        });
        check_same_frames(wrapped, by_lines);

        const image right = drawn([&] {
            CHECK(draw_text(box, "AB CD EF", f, {.align = text_align::right}) == rect{4, 0, 40, 16});
        });
        const image right_lines = drawn([&] {
            draw_text(point{4, 0}, "AB CD", f);
            draw_text(point{28, 8}, "EF", f);
        });
        check_same_frames(right, right_lines);

        SUBCASE("the layout box spans the lines, not the box") {
            const image centre = drawn([&] {
                CHECK(draw_text(rect{0, 0, 64, 32}, "AB\nC", f, {.align = text_align::center}) ==
                      rect{24, 0, 16, 16});
            });
            const image centre_lines = drawn([&] {
                draw_text(point{24, 0}, "AB", f);
                draw_text(point{28, 8}, "C", f);
            });
            check_same_frames(centre, centre_lines);
        }
        unregister_font(f);
    }

    TEST_CASE("the layout box: one empty line for empty text; spaces at a line's end left out") {
        neutrino::test::test_application app("draw_text bounds");
        const font_id f = bios();
        (void) drawn([&] {
            CHECK(draw_text(point{5, 6}, "", f) == rect{5, 6, 0, 8});
            CHECK(draw_text(point{5, 6}, "AB  ", f) == rect{5, 6, 16, 8});
            CHECK(draw_text(point{5, 6}, "AB", f, {.scale = 2.0f}) == rect{5, 6, 32, 16});
            CHECK(draw_text(point{5, 6}, "A\n", f) == rect{5, 6, 8, 16});
        });
        unregister_font(f);
    }

    TEST_CASE("scale: each glyph pixel becomes a block, and the glyphs move apart with it") {
        neutrino::test::test_application app("draw_text scale");
        const font_id f = bios();
        const image frame = drawn([&] { draw_text(point{1, 2}, "Ab", f, {.scale = 3.0f}); });
        check_lit_as(frame, bios_reference("Ab", 1, 2, 3), colors::white);
        unregister_font(f);
    }

    TEST_CASE("the colour tints: white glyphs take it, coloured glyphs are multiplied by it") {
        neutrino::test::test_application app("draw_text color");
        const font_id f = bios();
        const color amber{255, 235, 120, 255};
        const image frame = drawn([&] { draw_text(point{0, 0}, "KE", f, {.color = amber}); });
        check_lit_as(frame, bios_reference("KE", 0, 0), amber);

        const font_id c = coloured();
        const image plain = drawn([&] { draw_text(point{0, 0}, "A", c); });
        CHECK(same(at(plain, 0, 0), sand));
        const image tinted = drawn([&] { draw_text(point{0, 0}, "A", c, {.color = {128, 255, 0, 255}}); });
        CHECK(same(at(tinted, 0, 0), color{100, 200, 0, 255}, 1));
        CHECK_FALSE(lit(tinted, 3, 0)); // the glyph is 3 wide
        unregister_font(c);
        unregister_font(f);
    }

    // FM1 item 2: a coverage picture is white on every pixel, transparent ones included, so
    // linear filtering blends only coverage, never colour. Drawn on transparent black, a pixel's
    // alpha is the coverage the filter made, and its colour must be the tint scaled by it; a
    // picture with black transparent pixels would mix black in (tint x coverage squared).
    TEST_CASE("at x3 with linear filtering, glyph edges fade in the tint, not towards black") {
        neutrino::test::test_application app("draw_text linear");
        const font_id f = register_font(bios_font::cga_8x8, atlas_texture_format::automatic, texture_filter::linear);
        constexpr color tint{200, 40, 40, 255};
        const image frame = drawn([&] { draw_text(point{1, 1}, "AO", f, {.color = tint, .scale = 3.0f}); },
                                  color{0, 0, 0, 0});
        int full = 0;
        int edge = 0;
        int wrong = 0;
        for (int y = 0; y < target_h; ++y) {
            for (int x = 0; x < target_w; ++x) {
                const color p = at(frame, x, y);
                if (p.a == 0) {
                    continue;
                }
                const auto scaled = [&](std::uint8_t c) {
                    return static_cast <std::uint8_t>((int{c} * int{p.a} + 127) / 255);
                };
                const color want{scaled(tint.r), scaled(tint.g), scaled(tint.b), p.a};
                (p.a == 255 ? full : edge)++;
                if (!same(p, want, p.a == 255 ? 0 : 2) && wrong++ < 5) {
                    MESSAGE("(" << x << ", " << y << "): " << int{p.r} << "," << int{p.g} << "," << int{p.b} << ","
                            << int{p.a} << ", want " << int{want.r} << "," << int{want.g} << "," << int{want.b});
                }
            }
        }
        CHECK(full > 0); // full coverage reads the tint
        CHECK(edge > 0); // the filter blended
        CHECK(wrong == 0);
        unregister_font(f);
    }

    TEST_CASE("an indexed glyph's transparent index leaves the target alone") {
        neutrino::test::test_application app("draw_text indexed");
        const font_id f = indexed();
        const image frame = drawn([&] { draw_text(point{2, 2}, "O", f); });
        CHECK(same(at(frame, 2, 2), color{250, 120, 20, 255}));
        CHECK(same(at(frame, 5, 5), color{250, 120, 20, 255}));
        CHECK_FALSE(lit(frame, 3, 3)); // the hollow middle
        CHECK_FALSE(lit(frame, 4, 4));
        unregister_font(f);
    }

    TEST_CASE("what draw_text refuses") {
        neutrino::test::test_application app("draw_text refuses");
        const font_id f = bios();
        CHECK_THROWS_AS(draw_text(point{0, 0}, "A", font_id{}), std::runtime_error);
        CHECK_THROWS_AS(draw_text(point{0, 0}, "A", f, {.scale = 0.0f}), std::runtime_error);
        app.leave_scene();
        CHECK_THROWS_AS(draw_text(point{0, 0}, "", f), std::runtime_error); // a painter call
        CHECK_THROWS_AS(draw_text(rect{0, 0, 8, 8}, "", f), std::runtime_error);
        unregister_font(f);
    }
}

TEST_SUITE("neutrino::video::render_text") {
    TEST_CASE("render_text gives the pixels draw_text gives, on a target cleared alike") {
        neutrino::test::test_application app("render_text parity");
        const font_id f = bios();
        const font_id c = coloured();
        const font_id i = indexed();

        struct sample {
            const char* name;
            font_id font;
            point at;
            std::string_view text;
            text_params params;
        };
        const std::vector <sample> samples{
            {"left", f, {3, 5}, "Hello, KE!", {}},
            {"centre, two lines", f, {48, 1}, "GAME OVER\nCLICK", {.align = text_align::center}},
            {"right", f, {90, 9}, "right", {.align = text_align::right}},
            {"tinted", f, {0, 0}, "Tint", {.color = {255, 235, 120, 255}}},
            {"translucent", f, {0, 0}, "Half", {.color = {120, 200, 255, 128}}},
            {"scaled", f, {2, 2}, "Ab", {.scale = 2.0f}},
            {"coloured, partly translucent", c, {1, 1}, "AAA A", {.color = {200, 128, 255, 255}}},
            {"indexed with a transparent index", i, {1, 1}, "OO O", {.scale = 2.0f}},
            {"partly outside", f, {-4, -3}, "Edge", {}},
        };
        for (const auto& s : samples) {
            CAPTURE(s.name);
            const image on_gpu = drawn([&] { draw_text(s.at, s.text, s.font, s.params); });
            const image on_cpu = rendered([&](image& img) { render_text(img, s.at, s.text, s.font, s.params); });
            check_same_frames(on_gpu, on_cpu);
        }
        unregister_font(i);
        unregister_font(c);
        unregister_font(f);
    }

    TEST_CASE("what render_text refuses") {
        neutrino::test::test_application app("render_text refuses");
        const font_id f = bios();
        auto img = image::create_rgb(8, 8, pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        CHECK_THROWS_AS(render_text(*img, point{0, 0}, "A", font_id{}), std::runtime_error);
        CHECK_THROWS_AS(render_text(*img, point{0, 0}, "A", f, {.scale = -1.0f}), std::runtime_error);
        image empty;
        CHECK_THROWS_AS(render_text(empty, point{0, 0}, "A", f), std::runtime_error);
        unregister_font(f);
    }
}

TEST_SUITE("neutrino::video::text_mask") {
    // The bits of @p mask equal @p reference (a target-sized grid) in the mask's area.
    void check_mask_as(const bitmask& mask, const std::vector <bool>& reference) {
        int wrong = 0;
        for (int y = 0; y < mask.height(); ++y) {
            for (int x = 0; x < mask.width(); ++x) {
                const bool want = reference[static_cast <std::size_t>(y * target_w + x)];
                if (mask.get(x, y) != want && wrong++ < 5) {
                    MESSAGE("bit (" << x << ", " << y << ") should " << (want ? "" : "not ") << "be set");
                }
            }
        }
        CHECK(wrong == 0);
    }

    std::vector <bool> either(const std::vector <bool>& a, const std::vector <bool>& b) {
        std::vector <bool> out(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) {
            out[i] = a[i] || b[i];
        }
        return out;
    }

    TEST_CASE("a BIOS text's mask has the bits KE's per-pixel loop lit") {
        neutrino::test::test_application app("text_mask bios");
        const font_id f = bios();
        const bitmask mask = text_mask("Ag!{x", f);
        CHECK(mask.width() == 40);
        CHECK(mask.height() == 8);
        check_mask_as(mask, bios_reference("Ag!{x", 0, 0));

        const bitmask scaled = text_mask("Ab", f, {.scale = 2.0f});
        CHECK(scaled.width() == 32);
        CHECK(scaled.height() == 16);
        check_mask_as(scaled, bios_reference("Ab", 0, 0, 2));
        unregister_font(f);
    }

    TEST_CASE("the mask is the layout box, its lines aligned within the widest") {
        neutrino::test::test_application app("text_mask layout");
        const font_id f = bios();
        const bitmask centre = text_mask("A\nBBB", f, {.align = text_align::center});
        CHECK(centre.width() == 24);
        CHECK(centre.height() == 16);
        check_mask_as(centre, either(bios_reference("A", 8, 0), bios_reference("BBB", 0, 8)));

        const bitmask right = text_mask("A\nBBB", f, {.align = text_align::right});
        check_mask_as(right, either(bios_reference("A", 16, 0), bios_reference("BBB", 0, 8)));

        const bitmask empty = text_mask("", f);
        CHECK(empty.width() == 0);
        CHECK(empty.height() == 8);
        CHECK(text_mask("AB  ", f).width() == 16); // spaces at a line's end are not in the box
        const bitmask leading = text_mask("  A", f); // spaces at its start are
        CHECK(leading.width() == 24);
        check_mask_as(leading, bios_reference("  A", 0, 0));
        unregister_font(f);
    }

    TEST_CASE("a bit is set where the pixel is at least half covered; the colour is not used") {
        neutrino::test::test_application app("text_mask coverage");
        glyph_atlas_builder <glyph_atlas_format::rgba> b({.line_height = 1, .baseline = 1, .space_advance = 3});
        b.start_glyph(U'A', {.advance = 3});
        b.put(0, -1, color{255, 255, 255, 127});
        b.put(1, -1, color{40, 80, 120, 128});
        b.put(2, -1, color{255, 0, 0, 255});
        b.end_glyph();
        const font_id f = register_font(std::move(b).build(), atlas_texture_format::automatic,
                                        texture_filter::nearest);
        for (const color c : {colors::white, color{0, 0, 0, 0}}) {
            const bitmask mask = text_mask("A", f, {.color = c});
            REQUIRE(mask.width() == 3);
            CHECK_FALSE(mask.get(0, 0));
            CHECK(mask.get(1, 0));
            CHECK(mask.get(2, 0));
        }
        unregister_font(f);

        const font_id i = indexed();
        const bitmask ring = text_mask("O", i);
        CHECK(ring.get(0, 0));
        CHECK(ring.get(3, 3));
        CHECK_FALSE(ring.get(1, 1)); // the transparent index
        CHECK_FALSE(ring.get(2, 2));
        unregister_font(i);
    }

    TEST_CASE("text_mask needs no scene; it refuses an unknown font and a scale that is not positive") {
        neutrino::test::test_application app("text_mask refuses");
        const font_id f = bios();
        app.leave_scene();
        CHECK(text_mask("A", f).width() == 8);
        CHECK_THROWS_AS((void) text_mask("A", font_id{}), std::runtime_error);
        CHECK_THROWS_AS((void) text_mask("A", f, {.scale = 0.0f}), std::runtime_error);
        unregister_font(f);
    }
}
