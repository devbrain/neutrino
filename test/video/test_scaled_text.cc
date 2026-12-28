//
// Scaled text of antialiased scalable fonts: when text_params::scale or the target's logical
// presentation scales it, the font's face is drawn again at the scaled size and its glyphs are
// put on whole pixels of the target, at the pens and on the baselines of the font's own layout.
// The size is rounded to a whole pixel and capped at 512 (or the font's own size, when larger); a
// stretched presentation draws it for the more magnified axis. Text scaled and shown back at its
// own size, and 1-bit and bitmap glyphs, are drawn as before. render_text and text_mask draw what
// draw_text draws on a target without a presentation. A size not drawn for 120 frames is dropped,
// and a font's sizes go with it.
//
// Pixels are read back from offscreen targets on the software renderer, which truncates the
// coordinates it is given: a glyph a float short of its pixel would land one pixel off.
//
#include <doctest/doctest.h>

#include <neutrino/video/device.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/composite_draw.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/text_layout_engine.hh"

#include <onyx_font/text/utf8.hh>

#include <sdlpp/video/renderer.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace neutrino;

#if defined(ONYX_FONT_HAS_LOADER_TTF)
namespace {
    constexpr color backdrop{30, 40, 50, 255};

    std::vector <std::uint8_t> noto() {
        const auto path = std::filesystem::path(NEUTRINO_FONT_TEST_DATA_DIR) / "NotoSans-Regular-Latin1.ttf";
        std::ifstream in(path, std::ios::binary);
        REQUIRE(in.good());
        return {std::istreambuf_iterator <char>(in), std::istreambuf_iterator <char>()};
    }

    [[nodiscard]] loaded_font& loaded(font_id f) {
        return require_fonts_manager().get(f);
    }

    [[nodiscard]] std::vector <int> sizes_of(font_id f) {
        std::vector <int> out;
        for (const auto& s : loaded(f).sizes) {
            out.push_back(s.pixel_size);
        }
        return out;
    }

    // What @p draw leaves on a fresh target of @p pixels cleared to @p clear, render space @p logical
    // shown through @p mode (none: the target's own pixels), read back whole.
    [[nodiscard]] image drawn_on(dim pixels, std::optional <dim> logical, sdlpp::logical_presentation mode,
                                 const std::function <void()>& draw, const color& clear = backdrop) {
        auto t = texture::create(pixels, texture_access::target);
        REQUIRE(t.has_value());
        const auto bound = t->bind(clear);
        auto& r = get_renderer();
        if (logical) {
            REQUIRE(r.set_logical_presentation(logical->width, logical->height, mode).has_value());
        }
        draw();
        REQUIRE(r.set_logical_presentation(0, 0, sdlpp::logical_presentation::disabled).has_value());
        return r.read_pixels().value();
    }

    [[nodiscard]] image drawn_on(dim pixels, const std::function <void()>& draw) {
        return drawn_on(pixels, std::nullopt, sdlpp::logical_presentation::disabled, draw);
    }

    [[nodiscard]] image blank(dim pixels, const color& clear = backdrop) {
        auto img = image::create_rgb(pixels.width, pixels.height, pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        REQUIRE(img->fill(clear).has_value());
        return std::move(*img);
    }

    [[nodiscard]] color at(const image& frame, int x, int y) {
        const auto px = frame.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    // Both frames alike, but for rounding in the blend: the GPU target's and the CPU blit's differ
    // by one where antialiased glyphs are translucent. A glyph a pixel off differs by far more.
    void check_same_frames(const image& a, const image& b) {
        REQUIRE(a.width() == b.width());
        REQUIRE(a.height() == b.height());
        const auto near = [](std::uint8_t u, std::uint8_t v) { return std::abs(int{u} - int{v}) <= 1; };
        int differing = 0;
        for (int y = 0; y < static_cast <int>(a.height()); ++y) {
            for (int x = 0; x < static_cast <int>(a.width()); ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (!near(p.r, q.r) || !near(p.g, q.g) || !near(p.b, q.b)) {
                    if (differing++ < 5) {
                        MESSAGE("(" << x << ", " << y << "): " << int{p.r} << "," << int{p.g} << "," << int{p.b}
                                << " vs " << int{q.r} << "," << int{q.g} << "," << int{q.b});
                    }
                }
            }
        }
        CHECK(differing == 0);
    }

    // Every pixel that is not the backdrop.
    [[nodiscard]] std::optional <rect> lit_box(const image& frame, const color& clear = backdrop) {
        int left = static_cast <int>(frame.width());
        int top = static_cast <int>(frame.height());
        int right = -1;
        int bottom = -1;
        for (int y = 0; y < static_cast <int>(frame.height()); ++y) {
            for (int x = 0; x < static_cast <int>(frame.width()); ++x) {
                const color p = at(frame, x, y);
                if (p.r != clear.r || p.g != clear.g || p.b != clear.b) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if (right < 0) {
            return std::nullopt;
        }
        return rect{left, top, right - left + 1, bottom - top + 1};
    }

    // Where render space lies on the pixels: render x is pixel x0 + x * kx, render y pixel y0 + y * ky.
    struct mapping {
        float x0 = 0.0f;
        float y0 = 0.0f;
        float kx = 1.0f;
        float ky = 1.0f;
    };

    /**
     * What @p text (one line) of @p own, drawn at @p origin and @p scale on pixels @p m, is when
     * scaled: each glyph of @p big (own's face at the scaled size) put with its top-left on whole
     * pixels, at own's 26.6 pen and on own's baseline, both times the scale and the mapping --
     * drawn here glyph by glyph with render_text, which puts a glyph of big at its bearing and
     * offset from the point it is given. @p placed gets where each glyph with pixels lies,
     * relative to the mapping's origin.
     */
    [[nodiscard]] image composed(dim pixels, std::string_view text, font_id own, font_id big, point origin,
                                 float scale, const mapping& m, std::vector <rect>* placed = nullptr) {
        image out = blank(pixels);
        const font_properties own_props = get_font_properties(own);
        const font_properties big_props = get_font_properties(big);
        const float baseline = m.y0 + (static_cast <float>(origin.y)
                                       + static_cast <float>(own_props.baseline) * scale) * m.ky;
        const int top = static_cast <int>(std::floor(baseline + 0.5f)) - big_props.baseline;
        std::int64_t pen = 0;
        std::size_t pos = 0;
        while (pos < text.size()) {
            const auto [cp, bytes] = onyx_font::utf8_decode_one(text.substr(pos));
            const std::string_view one = text.substr(pos, static_cast <std::size_t>(bytes));
            pos += static_cast <std::size_t>(bytes);
            const auto g = get_glyph_properties(own, cp);
            REQUIRE(g.has_value());
            const auto pen_x = static_cast <float>(static_cast <double>(pen) * scale / 64.0);
            const float x = m.x0 + (static_cast <float>(origin.x) + pen_x) * m.kx;
            const int left = static_cast <int>(std::floor(x + 0.5f));
            render_text(out, point{left, top}, one, big);
            if (placed != nullptr) {
                const auto index = loaded(big).find_glyph(cp);
                REQUIRE(index.has_value());
                const rect picture = loaded(big).pixels->places[*index].picture;
                const glyph_properties& b = loaded(big).glyph_props[*index];
                if (picture.w > 0 && picture.h > 0) {
                    placed->push_back({left + b.bearing_x - static_cast <int>(m.x0),
                                       top + b.y_offset - static_cast <int>(m.y0), picture.w, picture.h});
                }
            }
            pen += std::lround(static_cast <double>(g->advance) * 64.0);
        }
        return out;
    }

    // The picture of @p cp in size @p size of @p f, and its properties there.
    struct sized_picture {
        rect picture;
        glyph_properties props;
        font_properties font_props;
    };

    [[nodiscard]] sized_picture picture_at(font_id f, int size, char32_t cp) {
        const auto index = loaded(f).find_glyph(cp);
        REQUIRE(index.has_value());
        for (const auto& s : loaded(f).sizes) {
            if (s.pixel_size == size) {
                return {s.pixels->places[*index].picture, s.glyph_props[*index], s.font_props};
            }
        }
        FAIL("no size " << size);
        return {};
    }

    constexpr std::string_view sample = "Hy, fog! W\u00e9g";

    // Whether SDL's float product n / k * k falls short of the pixel n: the software renderer,
    // which truncates it towards zero, would put an edge there a pixel nearer to the origin.
    [[nodiscard]] bool falls_short(int n, float k) {
        const float v = static_cast <float>(n) / k;
        return std::abs(v * k) < std::abs(static_cast <float>(n));
    }

    // @p one's lit pixels over @p into.
    void add_lit(image& into, const image& one) {
        for (int y = 0; y < static_cast <int>(one.height()); ++y) {
            for (int x = 0; x < static_cast <int>(one.width()); ++x) {
                const color p = at(one, x, y);
                if (p.r != backdrop.r || p.g != backdrop.g || p.b != backdrop.b) {
                    REQUIRE(into.put_pixel(x, y, p).has_value());
                }
            }
        }
    }
}

TEST_SUITE("neutrino::video::scaled_text") {
    TEST_CASE("under a 2x presentation an antialiased font is its face drawn at twice its size") {
        test::test_application app("scaled text 2x");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const font big = f.at_size(22.0f);
        const image got = drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale,
                                   [&] { draw_text(point{3, 2}, sample, f); });
        check_same_frames(got, composed({200, 48}, sample, f, big, {3, 2}, 1.0f, {0, 0, 2, 2}));
        CHECK(sizes_of(f) == std::vector <int>{22});
    }

    TEST_CASE("the pens are the layout's before rounding, times scale and presentation") {
        test::test_application app("scaled text pens");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        // 1.5 times in a 2x presentation: 33 pixels; a pen of 3 units at 1.5 is 4.5, drawn at 9
        // pixels, where a pen rounded to 5 units first would be drawn at 10.
        const font big = f.at_size(33.0f);
        const image got = drawn_on({300, 72}, dim{150, 36}, sdlpp::logical_presentation::integer_scale,
                                   [&] { draw_text(point{3, 2}, sample, f, {.scale = 1.5f}); });
        check_same_frames(got, composed({300, 72}, sample, f, big, {3, 2}, 1.5f, {0, 0, 2, 2}));
        CHECK(sizes_of(f) == std::vector <int>{33});
    }

    TEST_CASE("text_params::scale draws the face at the scaled size, rounded to a whole pixel") {
        test::test_application app("scaled text scale");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        SUBCASE("twice") {
            const font big = f.at_size(22.0f);
            const image got = drawn_on({200, 48}, [&] { draw_text(point{3, 2}, sample, f, {.scale = 2.0f}); });
            check_same_frames(got, composed({200, 48}, sample, f, big, {3, 2}, 2.0f, {}));
            CHECK(sizes_of(f) == std::vector <int>{22});
        }
        SUBCASE("1.5 times: 16.5 pixels drawn at 17") {
            const font big = f.at_size(17.0f);
            const image got = drawn_on({200, 48}, [&] { draw_text(point{3, 2}, sample, f, {.scale = 1.5f}); });
            check_same_frames(got, composed({200, 48}, sample, f, big, {3, 2}, 1.5f, {}));
            CHECK(sizes_of(f) == std::vector <int>{17});
        }
        SUBCASE("a size that rounds to the font's own is drawn with its own glyphs, at the exact pens") {
            const image got = drawn_on({200, 48}, [&] { draw_text(point{3, 2}, sample, f, {.scale = 1.03f}); });
            check_same_frames(got, composed({200, 48}, sample, f, f, {3, 2}, 1.03f, {}));
            CHECK(sizes_of(f).empty());
        }
    }

    TEST_CASE("render_text and text_mask draw what draw_text draws without a presentation") {
        test::test_application app("scaled text cpu");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        for (const float scale : {2.0f, 1.5f, 1.03f, 0.75f}) {
            CAPTURE(scale);
            const image on_gpu = drawn_on({200, 48}, [&] { draw_text(point{3, 2}, sample, f, {.scale = scale}); });
            image on_cpu = blank({200, 48});
            render_text(on_cpu, point{3, 2}, sample, f, {.scale = scale});
            check_same_frames(on_gpu, on_cpu);
        }
        // The mask is render_text's half-covered pixels: a twice-sized letter is its 22-pixel picture.
        const font big = f.at_size(22.0f);
        const bitmask magnified = text_mask("H", f, {.scale = 2.0f});
        const bitmask drawn_big = text_mask("H", big);
        int lit_magnified = 0;
        int lit_big = 0;
        for (int y = 0; y < magnified.height(); ++y) {
            for (int x = 0; x < magnified.width(); ++x) {
                lit_magnified += magnified.get(x, y) ? 1 : 0;
            }
        }
        for (int y = 0; y < drawn_big.height(); ++y) {
            for (int x = 0; x < drawn_big.width(); ++x) {
                lit_big += drawn_big.get(x, y) ? 1 : 0;
            }
        }
        CHECK(lit_magnified > 0);
        CHECK(lit_magnified == lit_big);
    }

    TEST_CASE("text scaled and shown back at its own size is drawn as before, its glyphs as pictures") {
        test::test_application app("scaled text as before");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const text_params half{.scale = 0.5f};
        const auto shown_2x = [](const std::function <void()>& draw) {
            return drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale, draw);
        };
        const image got = shown_2x([&] { draw_text(point{6, 4}, sample, f, half); });
        // What draw_text drew before: each glyph's picture where the layout puts it, at the scale.
        const image as_before = shown_2x([&] {
            const auto layout = detail::layout_text(sample, loaded(f), half, std::nullopt);
            for (const auto& line : layout.lines) {
                for (const auto& c : line.chars) {
                    if (c.glyph) {
                        draw_picture(point{6 + c.picture.x, 4 + c.picture.y}, atlas_address(loaded(f).atlas, *c.glyph),
                                     {.scale = half.scale});
                    }
                }
            }
        });
        REQUIRE(lit_box(got).has_value());
        check_same_frames(got, as_before);
        CHECK(sizes_of(f).empty());
    }

    TEST_CASE("1-bit and bitmap glyphs keep their pixels, scaled") {
        test::test_application app("scaled text 1-bit");
        const font mono = font::create(noto(), 0, {.pixel_size = 11.0f, .monochrome = true});
        const font bios = font::create(bios_font::cga_8x8);
        for (const font_id f : {font_id(mono), font_id(bios)}) {
            const image got = drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale,
                                       [&] { draw_text(point{3, 2}, "Hy, fog!", f); });
            REQUIRE(lit_box(got).has_value());
            int blocks_split = 0;
            for (int y = 0; y < 48; y += 2) {
                for (int x = 0; x < 200; x += 2) {
                    const color p = at(got, x, y);
                    for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{0, 1}, std::pair{1, 1}}) {
                        const color q = at(got, x + dx, y + dy);
                        blocks_split += p.r != q.r || p.g != q.g || p.b != q.b ? 1 : 0;
                    }
                }
            }
            CHECK(blocks_split == 0);
        }
        CHECK(sizes_of(mono).empty());
    }

    TEST_CASE("glyphs lie on the target's pixels under pixel_snap::logical too") {
        test::test_application app("scaled text snapped");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const auto write = [&] { draw_text(point{3, 2}, sample, f); };
        const image faithful = drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale, write);
        set_pixel_snap(pixel_snap::logical);
        const image snapped = drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale, write);
        set_pixel_snap(pixel_snap::off);
        check_same_frames(snapped, faithful);
    }

    TEST_CASE("render space starts at the whole pixel at or above-left of the presentation's corner") {
        test::test_application app("pixel mapping origin");
        // 211 pixels for 100 units twice: the picture is 200 wide, from x 5.5.
        std::optional <detail::pixel_mapping> m;
        const image got = drawn_on({211, 48}, dim{100, 24}, sdlpp::logical_presentation::letterbox, [&] {
            m = detail::pixel_mapping::of_bound_target();
            draw_rect_fill(rect{0, 0, 1, 1}, colors::white);
        });
        REQUIRE(m.has_value());
        CHECK(m->area.x == doctest::Approx(5.5));
        const fpoint origin = m->origin();
        CHECK(origin.x == 5.0f);
        CHECK(origin.y == 0.0f);
        CHECK(lit_box(got) == std::optional <rect>{rect{5, 0, 2, 2}});

        SUBCASE("overscanned, the picture's corner is left of the target: 189 pixels show 200 from x -5.5") {
            const image over = drawn_on({189, 48}, dim{100, 24}, sdlpp::logical_presentation::overscan, [&] {
                m = detail::pixel_mapping::of_bound_target();
                draw_rect_fill(rect{3, 0, 1, 1}, colors::white);
            });
            CHECK(m->area.x == doctest::Approx(-5.5));
            CHECK(m->origin().x == -6.0f);
            CHECK(lit_box(over) == std::optional <rect>{rect{0, 0, 2, 2}});
        }
    }

    TEST_CASE("letterboxed, render space starts at the whole pixel left of the picture's edge") {
        test::test_application app("scaled text letterbox");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const font big = f.at_size(22.0f);
        // 211 pixels for 100 units twice: the picture is 200 wide, from x 5.5.
        const image got = drawn_on({211, 48}, dim{100, 24}, sdlpp::logical_presentation::letterbox,
                                   [&] { draw_text(point{3, 2}, sample, f); });
        check_same_frames(got, composed({211, 48}, sample, f, big, {3, 2}, 1.0f, {5, 0, 2, 2}));
    }

    TEST_CASE("at seven times, every glyph lands on its own pixel, also where a float falls short") {
        test::test_application app("scaled text 7x");
        const font f = font::create(noto(), 0, {.pixel_size = 5.0f});
        // 1.2 times in a 7x presentation: 42 pixels, the pens 8.4 pixels a unit apart, so the
        // glyphs' left edges fall on pixels of every remainder by 7.
        const font big = f.at_size(42.0f);
        constexpr std::string_view lines[] = {"the quick brown fox jumps over", "the lazy dog, 0123456789 times"};
        const auto origin_of = [](int i) { return point{1 + i, 1 + 9 * i}; };
        const dim pixels{7 * 160, 7 * 20};
        const image got = drawn_on(pixels, dim{160, 20}, sdlpp::logical_presentation::integer_scale, [&] {
            for (int i = 0; i < 2; ++i) {
                draw_text(origin_of(i), lines[i], f, {.scale = 1.2f});
            }
        });
        image expected = blank(pixels);
        std::vector <rect> placed;
        for (int i = 0; i < 2; ++i) {
            add_lit(expected, composed(pixels, lines[i], f, big, origin_of(i), 1.2f, {0, 0, 7, 7}, &placed));
        }
        REQUIRE(std::count_if(placed.begin(), placed.end(), [](const rect& r) { return falls_short(r.x, 7.0f); }) > 0);
        check_same_frames(got, expected);
        CHECK(sizes_of(f) == std::vector <int>{42});
    }

    TEST_CASE("glyphs cut by the target's left and top edges land on their pixels too") {
        test::test_application app("scaled text at the edges");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        // 185 x 37 pixels show 100 x 20 units, 1.85 pixels a unit, from (0, 0): drawn at 20 pixels.
        const font big = f.at_size(20.0f);
        const float k = 185.0f / 100.0f;
        const point at_edges[] = {{-3, -4}, {-5, 8}, {-2, -6}};
        std::vector <rect> placed;
        for (const point p : at_edges) {
            CAPTURE(p);
            const image got = drawn_on({185, 37}, dim{100, 20}, sdlpp::logical_presentation::letterbox,
                                       [&] { draw_text(p, sample, f); });
            check_same_frames(got, composed({185, 37}, sample, f, big, p, 1.0f, {0, 0, k, k}, &placed));
        }
        // Some glyphs cross an edge from a pixel whose float product falls short: truncated towards
        // zero, they would land a pixel nearer to it.
        const auto cut_short = [&](const rect& r) {
            const bool across_left = r.x < 0 && r.x + r.w > 0 && falls_short(r.x, k);
            const bool across_top = r.y < 0 && r.y + r.h > 0 && falls_short(r.y, k);
            return across_left || across_top;
        };
        CHECK(std::count_if(placed.begin(), placed.end(), cut_short) > 0);
        CHECK(sizes_of(f) == std::vector <int>{20});
    }

    TEST_CASE("a stretched presentation draws the face for the more magnified axis") {
        test::test_application app("scaled text stretch");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        // Twice as wide, three times as high: drawn at 33 pixels, two thirds as wide.
        const image got = drawn_on({200, 72}, dim{100, 24}, sdlpp::logical_presentation::stretch,
                                   [&] { draw_text(point{3, 2}, "H", f); });
        REQUIRE(sizes_of(f) == std::vector <int>{33});
        const sized_picture h = picture_at(f, 33, U'H');
        const float fx = 2.0f / 3.0f;
        const int baseline = get_font_properties(f).baseline;
        const rect expected{static_cast <int>(std::floor(6.0f + static_cast <float>(h.props.bearing_x) * fx + 0.5f)),
                            static_cast <int>(std::floor(3.0f * static_cast <float>(2 + baseline)
                                                         + static_cast <float>(h.props.y_offset
                                                                               - h.font_props.baseline) + 0.5f)),
                            static_cast <int>(std::floor(static_cast <float>(h.picture.w) * fx + 0.5f)),
                            h.picture.h};
        const auto box = lit_box(got);
        REQUIRE(box.has_value());
        CHECK(*box == expected);
    }

    TEST_CASE("past 512 pixels the face is drawn at 512 and its glyphs magnified the rest") {
        test::test_application app("scaled text cap");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f, .glyphs = glyph_set::basic_latin});
        const text_params huge{.color = colors::white, .scale = 60.0f};
        image img = blank({300, 760}, colors::black);
        render_text(img, point{10, 0}, "I", f, huge);
        const image on_gpu = drawn_on({300, 760}, std::nullopt, sdlpp::logical_presentation::disabled,
                                      [&] { draw_text(point{10, 0}, "I", f, huge); }, colors::black);
        REQUIRE(sizes_of(f) == std::vector <int>{512});
        const sized_picture i = picture_at(f, 512, U'I');
        const float rest = 660.0f / 512.0f;
        for (const image* frame : std::initializer_list <const image*>{&img, &on_gpu}) {
            const auto box = lit_box(*frame, colors::black);
            REQUIRE(box.has_value());
            CHECK(box->w == static_cast <int>(std::floor(static_cast <float>(i.picture.w) * rest + 0.5f)));
            CHECK(box->h == static_cast <int>(std::floor(static_cast <float>(i.picture.h) * rest + 0.5f)));
        }
        check_same_frames(img, on_gpu);
    }

    TEST_CASE("a font larger than 512 pixels magnifies its own glyphs past it") {
        test::test_application app("scaled text big font");
        const font f = font::create(noto(), 0, {.pixel_size = 520.0f, .glyphs = glyph_set::basic_latin});
        image img = blank({600, 1200}, colors::black);
        render_text(img, point{10, 0}, "I", f, {.color = colors::white, .scale = 2.0f});
        CHECK(sizes_of(f).empty());
        const auto index = loaded(f).find_glyph(U'I');
        REQUIRE(index.has_value());
        const rect own = loaded(f).pixels->places[*index].picture;
        const auto box = lit_box(img, colors::black);
        REQUIRE(box.has_value());
        CHECK(box->w == 2 * own.w);
        CHECK(box->h == 2 * own.h);
    }

    TEST_CASE("the layout box is the font's own at every scale") {
        test::test_application app("scaled text layout");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const rect plain = draw_text(point{3, 2}, sample, f);
        rect magnified{};
        (void) drawn_on({200, 48}, dim{100, 24}, sdlpp::logical_presentation::integer_scale,
                        [&] { magnified = draw_text(point{3, 2}, sample, f); });
        CHECK(magnified == plain);
        CHECK(dim{plain.w, plain.h} == measure(sample, f));
    }

    TEST_CASE("a size not drawn for 120 frames is dropped with its atlas; one drawn every frame stays") {
        test::test_application app("scaled text frames");
        auto& fonts = require_fonts_manager();
        auto& textures = require_texture_registry();
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const auto write = [&] {
            (void) drawn_on({64, 32}, [&] { draw_text(point{0, 0}, "Ag", f, {.scale = 2.0f}); });
        };

        write();
        REQUIRE(loaded(f).sizes.size() == 1);
        REQUIRE(loaded(f).sizes.front().atlas.has_value());
        const atlas_id first = *loaded(f).sizes.front().atlas;
        CHECK(textures.contains(first));
        for (std::uint64_t i = 0; i < fonts_manager::sizes_kept_for; ++i) {
            fonts.begin_frame();
        }
        CHECK(loaded(f).sizes.size() == 1);
        fonts.begin_frame();
        CHECK(loaded(f).sizes.empty());
        CHECK_FALSE(textures.contains(first));

        write();
        REQUIRE(loaded(f).sizes.size() == 1);
        const atlas_id second = *loaded(f).sizes.front().atlas;
        for (int i = 0; i < 300; ++i) {
            fonts.begin_frame();
            write();
        }
        REQUIRE(loaded(f).sizes.size() == 1);
        CHECK(*loaded(f).sizes.front().atlas == second);

        SUBCASE("a size render_text drew has no atlas, and is dropped alike") {
            image img = blank({64, 32});
            render_text(img, point{0, 0}, "Ag", f, {.scale = 3.0f});
            REQUIRE(sizes_of(f) == std::vector <int>{22, 33});
            CHECK_FALSE(loaded(f).sizes.back().atlas.has_value());
            for (std::uint64_t i = 0; i <= fonts_manager::sizes_kept_for; ++i) {
                fonts.begin_frame();
            }
            CHECK(sizes_of(f).empty());
        }
    }

    TEST_CASE("a font takes its sizes' atlases with it") {
        test::test_application app("scaled text font gone");
        std::optional <font> f = font::create(noto(), 0, {.pixel_size = 11.0f});
        (void) drawn_on({64, 32}, [&] { draw_text(point{0, 0}, "Ag", *f, {.scale = 2.0f}); });
        REQUIRE(loaded(*f).sizes.size() == 1);
        const atlas_id sized = *loaded(*f).sizes.front().atlas;
        CHECK(require_texture_registry().contains(sized));
        f.reset();
        CHECK_FALSE(require_texture_registry().contains(sized));
    }

    TEST_CASE("an infinite scale is refused") {
        test::test_application app("scaled text infinite");
        const font f = font::create(noto(), 0, {.pixel_size = 11.0f});
        const float inf = std::numeric_limits <float>::infinity();
        CHECK_THROWS_AS((void) drawn_on({64, 32}, [&] { draw_text(point{0, 0}, "A", f, {.scale = inf}); }),
                        std::runtime_error);
        image img = blank({64, 32});
        CHECK_THROWS_AS(render_text(img, point{0, 0}, "A", f, {.scale = inf}), std::runtime_error);
    }
}
#endif
