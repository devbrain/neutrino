//
// Tests for scalable fonts (font_plan.md FM4 step 1): BGI and TrueType files registered at a size;
// what is rasterised (every vector glyph; the TrueType glyph set, extra glyphs and default glyph);
// font properties and advances from onyx; glyph pictures holding every pixel onyx draws, styled or
// not, so a label drawn by render_text is the label onyx draws; font_at_size sharing the face;
// texture filters; vector and outline decoders; failures.
//
// The BGI font is made here; the TrueType font is Noto Sans (SIL OFL), cut down to Latin-1 and a few
// more characters (test/video/data/fonts/README.md).
//
#include <doctest/doctest.h>

#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>

#include "test_application.hh"
#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/onyx_scalable_font.hh"

#include <onyx_font/font_registry.hh>
#include <onyx_font/text/font_source.hh>
#include <onyx_font/text/raster_target.hh>
#include <onyx_font/text/text_style.hh>
#include <onyx_font/text/utf8.hh>
#include <onyx_font/vector_font.hh>
#if defined(ONYX_FONT_HAS_LOADER_TTF)
#include <onyx_font/ttf_font.hh>
#endif

#include <sdlpp/video/texture.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    std::vector <std::uint8_t> read_font_file(std::string_view name) {
        const auto path = std::filesystem::path(NEUTRINO_FONT_TEST_DATA_DIR) / name;
        std::ifstream in(path, std::ios::binary);
        REQUIRE(in.good());
        return {std::istreambuf_iterator <char>(in), std::istreambuf_iterator <char>()};
    }

    // ---------------------------------------------------------------------------------------
    // A BGI stroke font: characters ' ' to '~', ascender 10, descender -3 (13 units high).
    // Drawn: 'A', 'H', 'I', 'V', 'X' (diagonals and crossings) and 'g' (a descender); the others
    // only advance. Coordinates are BGI's: y up from the baseline.
    // ---------------------------------------------------------------------------------------
    enum : int {
        bgi_end = 0,
        bgi_move = 2,
        bgi_draw = 3
    };

    struct bgi_cmd {
        int op;
        int x;
        int y;
    };

    std::vector <bgi_cmd> bgi_strokes(char ch) {
        switch (ch) {
            case ' ': return {{bgi_move, 4, 0}};
            case 'A': return {{bgi_move, 0, 0}, {bgi_draw, 3, 10}, {bgi_draw, 6, 0}, {bgi_move, 1, 4},
                              {bgi_draw, 5, 4}, {bgi_move, 8, 0}};
            case 'H': return {{bgi_move, 0, 0}, {bgi_draw, 0, 10}, {bgi_move, 6, 0}, {bgi_draw, 6, 10},
                              {bgi_move, 0, 5}, {bgi_draw, 6, 5}, {bgi_move, 8, 0}};
            case 'I': return {{bgi_move, 1, 0}, {bgi_draw, 1, 10}, {bgi_move, 3, 0}};
            case 'V': return {{bgi_move, 0, 10}, {bgi_draw, 3, 0}, {bgi_draw, 6, 10}, {bgi_move, 8, 0}};
            case 'X': return {{bgi_move, 0, 0}, {bgi_draw, 6, 10}, {bgi_move, 0, 10}, {bgi_draw, 6, 0},
                              {bgi_move, 8, 0}};
            case 'g': return {{bgi_move, 5, 5}, {bgi_draw, 5, -3}, {bgi_draw, 0, -3}, {bgi_move, 7, 0}};
            default: return {{bgi_move, 6, 0}};
        }
    }

    void put16(std::vector <std::uint8_t>& out, unsigned v) {
        out.push_back(static_cast <std::uint8_t>(v & 0xFF));
        out.push_back(static_cast <std::uint8_t>(v >> 8));
    }

    std::vector <std::uint8_t> make_bgi_font() {
        constexpr unsigned first = 0x20;
        constexpr unsigned count = 0x7F - first;
        constexpr unsigned header_size = 0x80;

        std::vector <std::uint8_t> strokes;
        std::vector <unsigned> offsets;
        std::vector <std::uint8_t> widths;
        for (unsigned ch = first; ch < first + count; ch++) {
            offsets.push_back(static_cast <unsigned>(strokes.size()));
            int width = 0;
            for (const auto& c : bgi_strokes(static_cast <char>(ch))) {
                // dx and dy are 7-bit; the opcode's high bit rides on dx, its low bit on dy
                strokes.push_back(static_cast <std::uint8_t>((c.x & 0x7F) | ((c.op >> 1) & 1) << 7));
                strokes.push_back(static_cast <std::uint8_t>((c.y & 0x7F) | (c.op & 1) << 7));
                width = c.x;
            }
            strokes.push_back(0); // end: opcode 0
            strokes.push_back(0);
            widths.push_back(static_cast <std::uint8_t>(width));
        }

        std::vector <std::uint8_t> f{'P', 'K', 0x08, 0x08};
        for (const char c : std::string_view("BGI Stroke Font for neutrino's tests\r\n")) {
            f.push_back(static_cast <std::uint8_t>(c));
        }
        f.push_back(0x1A);
        put16(f, header_size);
        f.insert(f.end(), {'T', 'E', 'S', 'T'});
        const std::size_t font_size_at = f.size();
        put16(f, 0);
        f.push_back(1); // version 1.0
        f.push_back(0);
        f.resize(header_size, 0);

        const std::size_t data_start = f.size();
        f.push_back(0x2B);
        put16(f, count);
        f.push_back(0);
        f.push_back(first);
        put16(f, 16 + 3 * count); // the strokes follow this header, the offsets and the widths
        f.push_back(0);           // scan flag
        f.push_back(10);          // origin to ascender
        f.push_back(0);           // origin to baseline
        f.push_back(static_cast <std::uint8_t>(-3)); // origin to descender
        f.insert(f.end(), {'T', 'E', 'S', 'T', 0});
        for (const auto o : offsets) {
            put16(f, o);
        }
        f.insert(f.end(), widths.begin(), widths.end());
        f.insert(f.end(), strokes.begin(), strokes.end());
        const auto font_size = static_cast <unsigned>(f.size() - data_start);
        f[font_size_at] = static_cast <std::uint8_t>(font_size & 0xFF);
        f[font_size_at + 1] = static_cast <std::uint8_t>(font_size >> 8);
        return f;
    }

    // onyx's own font over the same data, to compare with
    struct onyx_bgi {
        onyx_font::vector_font font;
        onyx_font::font_source source;

        explicit onyx_bgi(const std::vector <std::uint8_t>& data)
            : font(onyx_font::font_registry::instance().find_vector_decoder("bgi")->load(data)),
              source(onyx_font::font_source::from_vector(font)) {
        }
    };

    const loaded_font& loaded(font_id id) {
        return require_fonts_manager().get(id);
    }

    sdlpp::scale_mode filter_of(font_id id) {
        const auto& page = require_texture_registry().get(loaded(id).atlas, 0).first;
        const auto mode = page.native().get_scale_mode();
        REQUIRE(mode.has_value());
        return *mode;
    }

    onyx_font::render_style onyx_style(const font_style& s) {
        onyx_font::render_style style;
        if (s.bold) {
            style.style = style.style | onyx_font::text_style::bold;
        }
        if (s.italic) {
            style.style = style.style | onyx_font::text_style::italic;
        }
        return style;
    }

    // The alpha of every pixel of a w x h picture
    using alpha_picture = std::vector <std::uint8_t>;

    constexpr int canvas_w = 240;
    constexpr int canvas_h = 120;
    constexpr point text_at{20, 20};

    // render_text's pixels (white on transparent): their alpha
    alpha_picture rendered_alpha(std::string_view text, font_id font) {
        auto img = image::create_rgb(canvas_w, canvas_h, pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        REQUIRE(img->fill(color{0, 0, 0, 0}).has_value());
        render_text(*img, text_at, text, font);
        alpha_picture out(static_cast <std::size_t>(canvas_w * canvas_h));
        for (int y = 0; y < canvas_h; y++) {
            for (int x = 0; x < canvas_w; x++) {
                const auto px = img->get_pixel(x, y);
                REQUIRE(px.has_value());
                out[static_cast <std::size_t>(y * canvas_w + x)] = px->a;
            }
        }
        return out;
    }

    // What onyx draws for @p text: each glyph with the pen where neutrino's layout puts it (its 26.6
    // advances added up, rounded as layout rounds them), on the baseline the font's properties give,
    // blended over the glyphs before it as render_text blends.
    alpha_picture onyx_alpha(std::string_view text, font_id font, const onyx_font::font_source& source,
                             float size, const font_style& style) {
        const auto props = get_font_properties(font);
        alpha_picture out(static_cast <std::size_t>(canvas_w * canvas_h), 0);
        std::int64_t pen = 0;
        for (const char32_t cp : onyx_font::utf8_view(text)) {
            const int pen_x = text_at.x + static_cast <int>(std::lround(static_cast <double>(pen) / 64.0));
            const int pen_y = text_at.y + props.baseline;
            alpha_picture glyph(out.size(), 0);
            onyx_font::grayscale_max_target target(glyph.data(), canvas_w, canvas_h);
            if (style.bold || style.italic) {
                source.rasterize_styled_glyph(cp, size, target, pen_x, pen_y, onyx_style(style));
            } else {
                source.rasterize_glyph(cp, size, target, pen_x, pen_y);
            }
            for (std::size_t i = 0; i < out.size(); i++) {
                const int a = glyph[i];
                out[i] = static_cast <std::uint8_t>(a + (out[i] * (255 - a) + 127) / 255);
            }
            const auto g = get_glyph_properties(font, cp);
            REQUIRE(g.has_value());
            pen += std::lround(static_cast <double>(g->advance) * 64.0);
        }
        return out;
    }

    // Both pictures alike, but for rounding in the blend; both drew something.
    void check_same_alpha(const alpha_picture& got, const alpha_picture& expected) {
        int differing = 0;
        int lit = 0;
        for (std::size_t i = 0; i < got.size(); i++) {
            differing += std::abs(int{got[i]} - int{expected[i]}) > 1 ? 1 : 0;
            lit += expected[i] != 0 ? 1 : 0;
        }
        CHECK(lit > 0);
        CHECK(differing == 0);
    }

    // Every 26.6 pen of a run of @p n @p cp, as layout adds them up
    int run_width(font_id font, char32_t cp, int n) {
        const auto g = get_glyph_properties(font, cp);
        REQUIRE(g.has_value());
        const std::int64_t advance = std::lround(static_cast <double>(g->advance) * 64.0);
        return static_cast <int>(std::lround(static_cast <double>(advance * n) / 64.0));
    }

    // A vector decoder for "XBGI" + a BGI font, delegating to onyx's BGI decoder
    class prefixed_bgi_decoder : public vector_font_decoder {
        public:
            [[nodiscard]] std::string_view name() const noexcept override { return "prefixed bgi"; }
            [[nodiscard]] std::span <const std::string_view> extensions() const noexcept override { return {}; }

            [[nodiscard]] bool sniff(std::span <const std::uint8_t> data) const noexcept override {
                return data.size() > 4 && data[0] == 'X' && data[1] == 'B' && data[2] == 'G' && data[3] == 'I';
            }

            [[nodiscard]] std::vector <onyx_font::font_entry> enumerate(std::span <const std::uint8_t>) const override {
                return {};
            }

            [[nodiscard]] onyx_font::vector_font load(std::span <const std::uint8_t> data, std::size_t index) const override {
                return onyx_font::font_registry::instance().find_vector_decoder("bgi")->load(data.subspan(4), index);
            }
    };

#if defined(ONYX_FONT_HAS_LOADER_TTF)
    // An outline decoder for "XTTF" + a TrueType font, delegating to onyx's TrueType decoder
    class prefixed_ttf_decoder : public outline_font_decoder {
        public:
            [[nodiscard]] std::string_view name() const noexcept override { return "prefixed ttf"; }
            [[nodiscard]] std::span <const std::string_view> extensions() const noexcept override { return {}; }

            [[nodiscard]] bool sniff(std::span <const std::uint8_t> data) const noexcept override {
                return data.size() > 4 && data[0] == 'X' && data[1] == 'T' && data[2] == 'T' && data[3] == 'F';
            }

            [[nodiscard]] std::vector <onyx_font::font_entry> enumerate(std::span <const std::uint8_t>) const override {
                return {};
            }

            [[nodiscard]] onyx_font::ttf_font load(std::span <const std::uint8_t> data, std::size_t index) const override {
                return onyx_font::font_registry::instance().find_outline_decoder("ttf")->load(data.subspan(4), index);
            }
    };

    constexpr std::string_view noto = "NotoSans-Regular-Latin1.ttf";
#endif
}

TEST_SUITE("neutrino::video::scalable_font") {
    TEST_CASE("a BGI font: every glyph, its properties and advances from onyx") {
        neutrino::test::test_application app("bgi font");
        const auto data = make_bgi_font();
        const onyx_bgi reference(data);
        for (const float size : {13.0f, 19.5f}) {
            CAPTURE(size);
            const font_id id = register_font(data, 0, {.pixel_size = size});
            const auto& f = loaded(id);
            const auto m = reference.source.get_scaled_metrics(size);
            CHECK(f.font_props.baseline == std::lround(m.ascent));
            CHECK(f.font_props.line_height == std::lround(m.line_height));
            CHECK(f.font_props.space_advance == std::lround(reference.source.get_glyph_metrics(U' ', size).advance_x));
            CHECK(f.font_props.default_glyph == ' ');
            CHECK(f.glyph_props.size() == 0x7F - 0x20);
            for (char32_t cp = 0x20; cp < 0x7F; cp++) {
                CAPTURE(static_cast <std::uint32_t>(cp));
                CHECK(has_glyph(id, cp));
                const auto g = get_glyph_properties(id, cp);
                REQUIRE(g.has_value());
                CHECK(g->glyph == cp); // Latin-1: byte code = code point
                CHECK(g->advance == std::round(reference.source.get_glyph_metrics(cp, size).advance_x * 64.0f) / 64.0f);
            }
            CHECK_FALSE(has_glyph(id, U'é'));
            CHECK(get_glyph_properties(id, U'é')->glyph == ' '); // the default glyph
            CHECK(f.face != nullptr);
            unregister_font(id);
        }
    }

    TEST_CASE("a BGI label drawn at two sizes is the label onyx draws") {
        neutrino::test::test_application app("bgi label");
        const auto data = make_bgi_font();
        const onyx_bgi reference(data);
        for (const float size : {13.0f, 26.0f}) {
            CAPTURE(size);
            const font_id id = register_font(data, 0, {.pixel_size = size});
            check_same_alpha(rendered_alpha("HAVIgX", id), onyx_alpha("HAVIgX", id, reference.source, size, {}));
            unregister_font(id);
        }
    }

    TEST_CASE("styled BGI glyphs keep every pixel onyx draws") {
        neutrino::test::test_application app("bgi styles");
        const auto data = make_bgi_font();
        const onyx_bgi reference(data);
        for (const font_style style : {font_style{.bold = true}, font_style{.italic = true},
                                       font_style{.bold = true, .italic = true}}) {
            CAPTURE(style.bold);
            CAPTURE(style.italic);
            const font_id id = register_font(data, 0, {.pixel_size = 26.0f, .style = style});
            for (const std::string_view glyph : {"A", "H", "V", "X", "g"}) {
                CAPTURE(glyph);
                check_same_alpha(rendered_alpha(glyph, id), onyx_alpha(glyph, id, reference.source, 26.0f, style));
            }
            // Advances are the unstyled ones, as onyx lays text out
            CHECK(get_glyph_properties(id, U'H')->advance
                  == std::round(reference.source.get_glyph_metrics(U'H', 26.0f).advance_x * 64.0f) / 64.0f);
            unregister_font(id);
        }
    }

    TEST_CASE("font_at_size shares the face; the last size frees it") {
        neutrino::test::test_application app("font_at_size");
        const font_id small = register_font(make_bgi_font(), 0, {.pixel_size = 13.0f, .style = {.bold = true}});
        const font_id big = font_at_size(small, 26.0f);
        const auto& s = loaded(small);
        const auto& b = loaded(big);
        CHECK(s.face == b.face);
        CHECK(s.atlas != b.atlas);
        CHECK(b.font_props.line_height == 26);
        CHECK(b.face->options().style.bold); // the options go with the face
        const std::weak_ptr <const scalable_face> face = s.face;

        unregister_font(small);
        CHECK_FALSE(face.expired());
        // A size made from a size
        const font_id bigger = font_at_size(big, 39.0f);
        CHECK(loaded(bigger).font_props.line_height == 39);
        unregister_font(big);
        CHECK_FALSE(face.expired());
        unregister_font(bigger);
        CHECK(face.expired());
    }

    TEST_CASE("texture filters: nearest for 1-bit glyphs, linear for antialiased ones, or as asked") {
        neutrino::test::test_application app("font filters");
        const font_id bgi = register_font(make_bgi_font(), 0, {.pixel_size = 13.0f});
        CHECK(filter_of(bgi) == sdlpp::scale_mode::linear);
        const font_id bgi_nearest = register_font(make_bgi_font(), 0,
                                                  {.pixel_size = 13.0f, .filter = texture_filter::nearest});
        CHECK(filter_of(bgi_nearest) == sdlpp::scale_mode::nearest);
        const font_id bigger = font_at_size(bgi_nearest, 26.0f);
        CHECK(filter_of(bigger) == sdlpp::scale_mode::nearest);

        const font_id fon = register_font(read_font_file("HELVA.FON"));
        CHECK(filter_of(fon) == sdlpp::scale_mode::nearest);
        const font_id fon_linear = register_font(read_font_file("HELVA.FON"), 0, {.filter = texture_filter::linear});
        CHECK(filter_of(fon_linear) == sdlpp::scale_mode::linear);
#if defined(ONYX_FONT_HAS_LOADER_TTF)
        const font_id ttf = register_font(read_font_file(noto), 0, {.pixel_size = 16.0f});
        CHECK(filter_of(ttf) == sdlpp::scale_mode::linear);
        const font_id mono = register_font(read_font_file(noto), 0, {.pixel_size = 16.0f, .monochrome = true});
        CHECK(filter_of(mono) == sdlpp::scale_mode::nearest);
        unregister_font(ttf);
        unregister_font(mono);
#endif
        for (const font_id id : {bgi, bgi_nearest, bigger, fon, fon_linear}) {
            unregister_font(id);
        }
    }

    TEST_CASE("a bitmap font keeps its own size") {
        neutrino::test::test_application app("bitmap font size");
        const auto data = read_font_file("HELVA.FON");
        const font_id id = register_font(data);
        const auto own = static_cast <float>(onyx_font::font_registry::instance().find_bitmap_decoder(data)
                                             ->load(data, 0).get_metrics().pixel_height);
        CHECK(loaded(id).face == nullptr);
        CHECK_THROWS_AS((void)font_at_size(id, 2 * own), std::runtime_error);
        const font_id same = register_font(data, 0, {.pixel_size = own});
        CHECK(loaded(same).font_props.line_height == loaded(id).font_props.line_height);
        CHECK_THROWS_AS((void)register_font(data, 0, {.pixel_size = own + 1}), std::runtime_error);
        unregister_font(id);
        unregister_font(same);
    }

    TEST_CASE("a registered vector decoder is found by its data") {
        neutrino::test::test_application app("vector decoder");
        register_font_decoder(std::make_unique <prefixed_bgi_decoder>());
        auto data = make_bgi_font();
        data.insert(data.begin(), {'X', 'B', 'G', 'I'});
        const font_id id = register_font(data, 0, {.pixel_size = 13.0f});
        CHECK(has_glyph(id, U'H'));
        CHECK(loaded(id).font_props.line_height == 13);
        unregister_font(id);
        CHECK_THROWS_AS(register_font_decoder(std::unique_ptr <vector_font_decoder>{}), std::runtime_error);
        CHECK_THROWS_AS(register_font_decoder(std::unique_ptr <outline_font_decoder>{}), std::runtime_error);
    }

    TEST_CASE("scalable font failures") {
        neutrino::test::test_application app("scalable font failures");
        const auto data = make_bgi_font();
        CHECK_THROWS_AS((void)register_font(data), std::runtime_error); // no size
        CHECK_THROWS_AS((void)register_font(data, 0, {.pixel_size = -4.0f}), std::runtime_error);
        CHECK_THROWS_AS((void)register_font(data, 0, {.pixel_size = std::nanf("")}), std::runtime_error);
        auto broken = data;
        broken.resize(0x90); // the strokes are gone
        CHECK_THROWS_AS((void)register_font(broken, 0, {.pixel_size = 13.0f}), std::runtime_error);

        const font_id id = register_font(data, 0, {.pixel_size = 13.0f});
        CHECK_THROWS_AS((void)font_at_size(id, 0.0f), std::runtime_error);
        CHECK_THROWS_AS((void)font_at_size(font_id{}, 13.0f), std::runtime_error);
        unregister_font(id);
    }

#if defined(ONYX_FONT_HAS_LOADER_TTF)
    TEST_CASE("a TrueType font: Latin-1, extra glyphs, the default glyph") {
        neutrino::test::test_application app("ttf glyph set");
        const auto data = read_font_file(noto);
        const font_id latin1 = register_font(data, 0, {.pixel_size = 16.0f});
        CHECK(has_glyph(latin1, U'A'));
        CHECK(has_glyph(latin1, U'é'));
        CHECK(has_glyph(latin1, U'ÿ'));
        CHECK_FALSE(has_glyph(latin1, U'€')); // in the face, not in the set
        CHECK(get_font_properties(latin1).default_glyph == '?');
        CHECK(get_glyph_properties(latin1, U'€')->glyph == '?');
        CHECK(loaded(latin1).glyph_props.size() == 95 + 96); // U+0020-007E, U+00A0-00FF

        const font_id basic = register_font(data, 0, {.pixel_size = 16.0f, .glyphs = glyph_set::basic_latin});
        CHECK(has_glyph(basic, U'~'));
        CHECK_FALSE(has_glyph(basic, U'é'));
        CHECK(loaded(basic).glyph_props.size() == 95);

        // U+4E00 is not in the face: left out, it draws the default glyph
        const font_id extra = register_font(data, 0, {.pixel_size = 16.0f, .extra_glyphs = U"€…一"});
        CHECK(has_glyph(extra, U'€'));
        CHECK(has_glyph(extra, U'…'));
        CHECK_FALSE(has_glyph(extra, U'一'));
        CHECK(get_glyph_properties(extra, U'一')->glyph == '?');
        // The extra glyphs are kept for other sizes
        const font_id extra_big = font_at_size(extra, 24.0f);
        CHECK(has_glyph(extra_big, U'€'));

        for (const font_id id : {latin1, basic, extra, extra_big}) {
            unregister_font(id);
        }
    }

    TEST_CASE("TrueType properties and advances come from onyx, at fractional sizes too") {
        neutrino::test::test_application app("ttf metrics");
        const auto data = read_font_file(noto);
        const auto reference = onyx_font::font_source::from_ttf_bytes(data);
        REQUIRE(reference.is_valid());
        for (const float size : {12.0f, 13.3f, 24.0f}) {
            CAPTURE(size);
            const font_id id = register_font(data, 0, {.pixel_size = size});
            const auto m = reference.get_scaled_metrics(size);
            const auto props = get_font_properties(id);
            CHECK(props.baseline == std::lround(m.ascent));
            CHECK(props.line_height == std::lround(m.line_height));
            CHECK(props.space_advance == std::lround(reference.get_glyph_metrics(U' ', size).advance_x));
            for (const char32_t cp : {U'i', U'W', U'é', U'?'}) {
                CHECK(get_glyph_properties(id, cp)->advance
                      == std::round(reference.get_glyph_metrics(cp, size).advance_x * 64.0f) / 64.0f);
            }
            // Fractional advances add up in 26.6, rounded once
            CHECK(measure("iiiiiiiiiiiiiiiiiiii", id).width == run_width(id, U'i', 20));
            unregister_font(id);
        }
    }

    TEST_CASE("a TrueType label drawn at two sizes is the label onyx draws") {
        neutrino::test::test_application app("ttf label");
        const auto data = read_font_file(noto);
        for (const bool monochrome : {false, true}) {
            CAPTURE(monochrome);
            auto reference = onyx_font::font_source::from_ttf_bytes(data);
            REQUIRE(reference.is_valid());
            reference.set_monochrome(monochrome);
            for (const float size : {14.0f, 27.5f}) {
                CAPTURE(size);
                const font_id id = register_font(data, 0, {.pixel_size = size, .monochrome = monochrome});
                check_same_alpha(rendered_alpha("Hejlo, Wörld!", id),
                                 onyx_alpha("Hejlo, Wörld!", id, reference, size, {}));
                unregister_font(id);
            }
        }
    }

    TEST_CASE("styled TrueType glyphs keep every pixel onyx draws") {
        neutrino::test::test_application app("ttf styles");
        const auto data = read_font_file(noto);
        const auto reference = onyx_font::font_source::from_ttf_bytes(data);
        REQUIRE(reference.is_valid());
        for (const font_style style : {font_style{.bold = true}, font_style{.italic = true},
                                       font_style{.bold = true, .italic = true}}) {
            CAPTURE(style.bold);
            CAPTURE(style.italic);
            const font_id id = register_font(data, 0, {.pixel_size = 30.0f, .style = style});
            for (const std::string_view glyph : {"f", "j", "W", "g", "Q"}) {
                CAPTURE(glyph);
                check_same_alpha(rendered_alpha(glyph, id), onyx_alpha(glyph, id, reference, 30.0f, style));
            }
            unregister_font(id);
        }
    }

    TEST_CASE("a registered outline decoder is found by its data") {
        neutrino::test::test_application app("outline decoder");
        register_font_decoder(std::make_unique <prefixed_ttf_decoder>());
        auto data = read_font_file(noto);
        data.insert(data.begin(), {'X', 'T', 'T', 'F'});
        const font_id id = register_font(data, 0, {.pixel_size = 16.0f});
        data.clear(); // the face keeps its own copy of the bytes
        data.shrink_to_fit();
        const font_id bigger = font_at_size(id, 32.0f);
        CHECK(has_glyph(bigger, U'é'));
        CHECK(get_font_properties(bigger).line_height > get_font_properties(id).line_height);
        unregister_font(id);
        unregister_font(bigger);
    }

    TEST_CASE("a TrueType font needs a size") {
        neutrino::test::test_application app("ttf failures");
        const auto data = read_font_file(noto);
        CHECK_THROWS_AS((void)register_font(data), std::runtime_error);
        CHECK_THROWS_AS((void)register_font(data, 3, {.pixel_size = 16.0f}), std::runtime_error); // no such face
    }
#endif
}
