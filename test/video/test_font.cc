//
// Tests for fonts: the code point mapping kept as glyph indices (own glyph, default glyph, none); onyx bitmap fonts
// drawn into glyph atlases (metrics, ABC spacing, charset mapping incl. CP437's control-byte
// pictures); bitmap font decoders (built-in detection of FON files, custom decoders, failures);
// BIOS and XLIB fonts, the XLIB ones drawn as XLIB drew them; the Chen, Cyest Graph, GrafX, SPX
// and Pix2 fonts, HYENA's grey levels as coverage, LITTN2 scalable; a font as a type: move-only,
// unregistered when it goes, an id only from one that stays.
//
#include <doctest/doctest.h>

#include <neutrino/video/text/font.hh>

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>

#include "image_atlas_access.hh"
#include "test_application.hh"
#include "services/service_access.hh"
#include "video/text/fonts_manager.hh"
#include "video/text/glyph_atlas_access.hh"
#include "video/text/glyph_mapping_access.hh"
#include "video/text/onyx_bitmap_font.hh"

#include <onyx_font/bios_font.hh>
#include <onyx_font/charset.hh>
#include <onyx_font/chen_font.hh>
#include <onyx_font/cygraph_font.hh>
#include <onyx_font/grafx_font.hh>
#include <onyx_font/pix2_font.hh>
#include <onyx_font/spx_font.hh>
#include <onyx_font/xlib_font.hh>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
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

    // 'A': 3x4 block, A = -1, B = 3, C = 2 (advance 4, ink starts left of the pen).
    // 'B': 2x4, only the bottom row lit, no ABC (advance = width 2).
    // 'C': 2x4, blank (the break char).
    // Ascent 3, pixel height 4, external leading 1; default char 'B'.
    onyx_font::bitmap_font synthetic_font() {
        onyx_font::bitmap_builder builder;
        (void)builder.add_glyph_from_fn(3, 4, [](auto, auto) { return true; });
        (void)builder.add_glyph_from_fn(2, 4, [](auto, auto y) { return y == 3; });
        (void)builder.add_glyph_from_fn(2, 4, [](auto, auto) { return false; });
        auto storage = std::move(builder).build();
        std::vector <onyx_font::glyph_spacing> spacing(3);
        spacing[0] = {std::int16_t{-1}, std::uint16_t{3}, std::int16_t{2}};
        onyx_font::font_metrics m;
        m.ascent = 3;
        m.pixel_height = 4;
        m.external_leading = 1;
        m.avg_width = 2;
        return {"synthetic", 'A', 'C', 'B', 'C', m, std::move(spacing), std::move(storage)};
    }

    // The glyphs of registered font @p f against onyx font @p onyx, code by code: each code's own
    // glyph, its advance, and its picture holding each pixel of the onyx glyph, opaque for ink
    // or, with @p coverage, the alpha of its value. Returns the codes that differ.
    int glyph_mismatches(const font& f, const onyx_font::bitmap_font& onyx,
                         std::span <const std::uint8_t> coverage = {}) {
        const auto& loaded = require_fonts_manager().get(f);
        REQUIRE(loaded.pixels != nullptr);
        int mismatches = 0;
        for (const auto& [code, g] : onyx.get_codes()) {
            const char32_t cp = onyx_font::decode_char(onyx.get_charset(), static_cast <std::uint8_t>(code));
            const auto index = loaded.own_glyph(cp);
            if (!index) {
                mismatches++;
                continue;
            }
            const auto& p = loaded.glyph_props[*index];
            const auto& s = onyx.get_spacing_at(g);
            const auto glyph = onyx.get_glyph_at(g);
            const int a = s.a_space.value_or(0);
            const int advance = a + s.b_space.value_or(glyph.width()) + s.c_space.value_or(0);
            bool same = p.advance == static_cast <float>(advance);
            const auto& place = loaded.pixels->places[*index];
            const auto& page = loaded.pixels->pages[place.page];
            for (std::uint16_t y = 0; y < glyph.height(); y++) {
                for (std::uint16_t x = 0; x < glyph.width(); x++) {
                    // Bitmap rows start at the cell top, the A space left of the ink
                    const int px = a + x - p.bearing_x;
                    const int py = y - p.y_offset;
                    int alpha = 0;
                    if (px >= 0 && py >= 0 && px < place.picture.w && py < place.picture.h) {
                        const auto pixel = page.get_pixel(place.picture.x + px, place.picture.y + py);
                        REQUIRE(pixel.has_value());
                        alpha = pixel->a;
                    }
                    int expected = 0;
                    if (glyph.pixel(x, y)) {
                        expected = coverage.empty() ? 255 : coverage[glyph.value(x, y)];
                    }
                    same = same && alpha == expected;
                }
            }
            if (!same) {
                mismatches++;
            }
        }
        return mismatches;
    }

    // Registered font @p f, made from onyx font @p onyx: its rows, its baseline, its glyphs.
    void check_built_in(const font& f, const onyx_font::bitmap_font& onyx) {
        CAPTURE(std::string(onyx.get_name()));
        const auto props = get_font_properties(f);
        const auto& m = onyx.get_metrics();
        CHECK(props.line_height == m.pixel_height + m.external_leading);
        CHECK(props.baseline == m.ascent);
        CHECK(glyph_mismatches(f, onyx) == 0);
    }

    constexpr std::array <std::uint8_t, 4> synthetic_magic{'N', 'T', 'F', '0'};

    class synthetic_decoder final : public bitmap_font_decoder {
        public:
            [[nodiscard]] std::string_view name() const noexcept override { return "synthetic"; }

            [[nodiscard]] std::span <const std::string_view> extensions() const noexcept override {
                static constexpr std::array <std::string_view, 1> ext{".ntf"};
                return ext;
            }

            [[nodiscard]] bool sniff(std::span <const std::uint8_t> data) const noexcept override {
                return data.size() >= synthetic_magic.size() &&
                       std::equal(synthetic_magic.begin(), synthetic_magic.end(), data.begin());
            }

            [[nodiscard]] std::vector <onyx_font::font_entry> enumerate(std::span <const std::uint8_t>) const override {
                return {};
            }

            [[nodiscard]] onyx_font::bitmap_font load(std::span <const std::uint8_t>, std::size_t index) const override {
                if (index != 0) {
                    throw std::invalid_argument("only face 0");
                }
                return synthetic_font();
            }
    };

    const glyph_properties& glyph_of(const loaded_font& f, char32_t cp) {
        const auto idx = f.find_glyph(cp);
        REQUIRE(idx.has_value());
        return f.glyph_props[*idx];
    }
}

TEST_SUITE("neutrino::font lookup") {
    std::vector <glyph_properties> three_glyphs() {
        return {{.glyph = 'a'}, {.glyph = 'b'}, {.glyph = '?'}};
    }

    TEST_CASE("glyph ids as code points") {
        const auto mapping = glyph_ids_as_code_points(three_glyphs());
        CHECK(mapping.find(U'a') == 'a');
        CHECK(mapping.find(U'b') == 'b');
        CHECK(mapping.find(U'?') == '?');
        CHECK_FALSE(mapping.find(U'c'));
        CHECK(detail::glyph_mapping_access::range_count(mapping) == 2); // a-b merged
    }

    TEST_CASE("a code point finds its glyph, else the default glyph") {
        const loaded_font f({}, {.default_glyph = '?'}, three_glyphs(), glyph_ids_as_code_points(three_glyphs()));
        CHECK(f.find_glyph(U'b') == 1);
        CHECK(f.find_glyph(U'z') == 2);
        CHECK(f.default_index == 2);
    }

    TEST_CASE("no glyph and no default glyph finds nothing") {
        const loaded_font f({}, {.default_glyph = '#'}, three_glyphs(), glyph_ids_as_code_points(three_glyphs()));
        CHECK_FALSE(f.default_index.has_value());
        CHECK_FALSE(f.find_glyph(U'z').has_value());
    }

    TEST_CASE("a mapping naming a glyph id the font does not have throws") {
        glyph_mapping missing;
        missing.bind(U'x', 'c');
        CHECK_THROWS_AS(loaded_font({}, {}, three_glyphs(), missing), std::runtime_error);
        glyph_mapping runs_past;
        runs_past.bind(U'x', U'{', 'a'); // x, y, z -> a, b, c
        CHECK_THROWS_AS(loaded_font({}, {}, three_glyphs(), runs_past), std::runtime_error);
    }

    TEST_CASE("a mapping is kept as glyph indices, in any glyph order") {
        // Glyph ids 30, 10, 11, 12, 20: indices 0..4.
        std::vector <glyph_properties> g{{.glyph = 30}, {.glyph = 10}, {.glyph = 11}, {.glyph = 12}, {.glyph = 20}};
        glyph_mapping m;
        m.bind(U'a', U'd', 10);
        m.bind(U'A', U'D', 10);
        m.bind(U'x', 30);
        m.bind(U'0', 20);
        const loaded_font f({}, {.default_glyph = 30}, std::move(g), m);
        CHECK(f.find_glyph(U'a') == 1);
        CHECK(f.find_glyph(U'c') == 3);
        CHECK(f.find_glyph(U'B') == 2);
        CHECK(f.find_glyph(U'x') == 0);
        CHECK(f.find_glyph(U'0') == 4);
        CHECK(f.own_glyph(U'a') == 1);
        CHECK_FALSE(f.own_glyph(U'q'));
        CHECK(f.find_glyph(U'q') == 0); // the default glyph
        CHECK(detail::glyph_mapping_access::range_count(f.lookup) == 4);
    }
}

TEST_SUITE("neutrino::font onyx bitmap fonts") {
    TEST_CASE("font properties come from the onyx metrics") {
        const auto c = convert_bitmap_font(synthetic_font());
        const auto f = c.glyphs.get_font_properties();
        CHECK(f.baseline == 3);
        CHECK(f.line_height == 5);
        CHECK(f.space_advance == 2); // the break char 'C'
        CHECK(f.default_glyph == 'B');
        CHECK(c.glyphs.glyph_count() == 3);
    }

    TEST_CASE("ABC spacing gives the advance; ink position gives bearing and offset") {
        const auto c = convert_bitmap_font(synthetic_font());
        const auto& atlas = detail::glyph_atlas_access::atlas(c.glyphs);

        const auto& a = c.glyphs.get_glyph_properties(0);
        CHECK(a.glyph == 'A');
        CHECK(a.advance == 4);   // -1 + 3 + 2
        CHECK(a.bearing_x == -1);
        CHECK(a.y_offset == 0);  // ink from the cell top
        CHECK(atlas.picture_size(0) == dim{3, 4});

        const auto& b = c.glyphs.get_glyph_properties(1);
        CHECK(b.advance == 2);   // no ABC: the bitmap width
        CHECK(b.bearing_x == 0);
        CHECK(b.y_offset == 3);  // only the bottom row, at the baseline
        CHECK(atlas.picture_size(1) == dim{2, 1});

        const auto& space = c.glyphs.get_glyph_properties(2);
        CHECK(space.advance == 2);
        CHECK(atlas.picture_size(2) == dim{0, 0});
    }

    TEST_CASE("the lookup maps code points to the font's bytes") {
        const auto c = convert_bitmap_font(synthetic_font());
        CHECK(c.mapping.find(U'A') == 'A');
        CHECK(c.mapping.find(U'C') == 'C');
        CHECK_FALSE(c.mapping.find(U'@'));
        CHECK_FALSE(c.mapping.find(U'D'));
        CHECK(detail::glyph_mapping_access::range_count(c.mapping) == 1);
    }

    TEST_CASE("a font mapping its codes: shared glyphs, code points past a byte, multi-bit pixels") {
        // Glyph 0: 2x2, 4-bit, values 0 (transparent), 3, 15, 0; glyph 1: 3x1 full; glyph 2: never shown
        onyx_font::bitmap_builder builder(onyx_font::bit_order::msb_first, 4, 0);
        {
            auto w = builder.reserve_glyph(2, 2);
            w.set_value(1, 0, 3);
            w.set_value(0, 1, 15);
        }
        {
            auto w = builder.reserve_glyph(3, 1);
            for (std::uint16_t x = 0; x < 3; x++) {
                w.set_value(x, 0, 9);
            }
        }
        (void)builder.reserve_glyph(1, 1);
        onyx_font::font_metrics m;
        m.ascent = 2;
        m.pixel_height = 2;
        m.avg_width = 2;
        const std::vector <onyx_font::code_glyph> codes{{U'A', 0}, {U'\u00C4', 0}, {U'\u4E00', 1}};
        const onyx_font::bitmap_font font("mapped", codes, U'A', U' ', m, std::vector <onyx_font::glyph_spacing>(3),
                                          std::move(builder).build());

        const auto c = convert_bitmap_font(font);
        CHECK(c.glyphs.glyph_count() == 2); // the glyph no code shows is left out
        const auto f = c.glyphs.get_font_properties();
        CHECK(f.default_glyph == 'A');
        CHECK(f.space_advance == 2); // no space glyph: the average width

        // A glyph's id is the first code that shows it
        CHECK(c.mapping.find(U'A') == 'A');
        CHECK(c.mapping.find(U'\u00C4') == 'A');
        CHECK(c.mapping.find(U'\u4E00') == 0x4E00u);
        CHECK_FALSE(c.mapping.find(U'B'));

        // Every value but the transparent one is ink
        const auto& atlas = detail::glyph_atlas_access::atlas(c.glyphs);
        CHECK(c.glyphs.get_glyph_properties(0).glyph == 'A');
        CHECK(atlas.picture_size(0) == dim{2, 2});
        CHECK(c.glyphs.get_glyph_properties(1).glyph == 0x4E00u);
        CHECK(atlas.picture_size(1) == dim{3, 1});
    }

    TEST_CASE("BIOS 8x16: 256 CP437 glyphs, control-byte pictures reachable") {
        const auto& bios = onyx_font::bios_font_8x16();
        const auto c = convert_bitmap_font(bios);
        CHECK(c.glyphs.glyph_count() == 256);
        const auto f = c.glyphs.get_font_properties();
        CHECK(f.line_height == 16);
        CHECK(f.baseline == bios.get_metrics().ascent);
        CHECK(f.space_advance == 8);

        CHECK(c.mapping.find(U'A') == 0x41u);
        CHECK(c.mapping.find(U'░') == 0xB0u); // light shade
        CHECK(c.mapping.find(U'é') == 0x82u); // e acute
        CHECK(c.mapping.find(U'☺') == 0x01u); // smiley, the picture of byte 1
        CHECK(c.mapping.find(U'\u0001') == 0x01u); // the control code reaches the same glyph
        CHECK(c.mapping.find(U'⌂') == 0x7Fu); // house
        CHECK_FALSE(c.mapping.find(U'€')); // no euro in CP437

        const auto& atlas = detail::glyph_atlas_access::atlas(c.glyphs);
        CHECK(atlas.picture_size(0xDB) == dim{8, 16}); // full block fills the cell
        CHECK(c.glyphs.get_glyph_properties(0xDB).bearing_x == 0);
        CHECK(c.glyphs.get_glyph_properties(0xDB).y_offset == 0);
        CHECK(atlas.picture_size(0x20) == dim{0, 0}); // space
        for (std::size_t i = 0; i < 256; i++) {
            CHECK(c.glyphs.get_glyph_properties(i).advance == 8);
        }
    }

    TEST_CASE("bios_font_rows: each BIOS font's ROM table, the one its font is made from") {
        const struct {
            bios_font which;
            std::span <const std::uint8_t> rows;
            std::size_t size;
        } fonts[] = {{bios_font::cga_8x8, onyx_font::bios_font_8x8_rows(), 2048},
                     {bios_font::ega_8x14, onyx_font::bios_font_8x14_rows(), 3584},
                     {bios_font::vga_8x16, onyx_font::bios_font_8x16_rows(), 4096}};
        for (const auto& f : fonts) {
            CAPTURE(static_cast <int>(f.which));
            const std::span <const std::uint8_t> rows = bios_font_rows(f.which);
            CHECK(rows.data() == f.rows.data());
            CHECK(rows.size() == f.size);
        }
        // Row 5 of the VGA 'A': its two legs
        CHECK(bios_font_rows(bios_font::vga_8x16)[0x41 * 16 + 5] == 0xC6);
        CHECK_THROWS_AS((void)bios_font_rows(static_cast <bios_font>(3)), std::runtime_error);
    }
}

TEST_SUITE("neutrino::font onyx bitmap pixels") {
    TEST_CASE("every BIOS glyph's picture holds exactly the font's lit pixels") {
        for (const auto* bios : {&onyx_font::bios_font_8x8(), &onyx_font::bios_font_8x14(),
                                 &onyx_font::bios_font_8x16()}) {
            const auto c = convert_bitmap_font(*bios);
            const auto& atlas = detail::glyph_atlas_access::atlas(c.glyphs);
            int mismatches = 0;
            for (unsigned ch = 0; ch < 256; ch++) {
                const auto glyph = bios->get_glyph(static_cast <std::uint8_t>(ch));
                const auto& p = c.glyphs.get_glyph_properties(ch);
                const auto place = atlas_test::place(atlas, ch);
                const dim size = atlas.picture_size(ch);
                for (int y = 0; y < glyph.height(); y++) {
                    for (int x = 0; x < glyph.width(); x++) {
                        // BIOS glyphs have no A space; bitmap row 0 is the cell top.
                        const int px = x - p.bearing_x;
                        const int py = y - p.y_offset;
                        bool lit = false;
                        if (px >= 0 && py >= 0 && px < size.width && py < size.height) {
                            const auto pixel = atlas_test::page(atlas, place.page)
                                .get_pixel(place.dest.x + px, place.dest.y + py);
                            REQUIRE(pixel.has_value());
                            lit = pixel->a == 255;
                        }
                        if (lit != glyph.pixel(static_cast <std::uint16_t>(x), static_cast <std::uint16_t>(y))) {
                            mismatches++;
                        }
                    }
                }
            }
            CHECK(mismatches == 0);
        }
    }
}

// A font is move-only, as a texture is, and there is no empty one; it gives its id only while
// it stays, so an id taken from one about to go does not compile.
static_assert(!std::is_default_constructible_v <font>);
static_assert(!std::is_copy_constructible_v <font>);
static_assert(!std::is_copy_assignable_v <font>);
static_assert(std::is_nothrow_move_constructible_v <font>);
static_assert(std::is_nothrow_move_assignable_v <font>);
static_assert(std::is_convertible_v <const font&, font_id>);
static_assert(std::is_convertible_v <font&, font_id>);
static_assert(!std::is_convertible_v <font, font_id>);
static_assert(!std::is_convertible_v <font&&, font_id>);
static_assert(!std::is_convertible_v <const font&&, font_id>);

TEST_SUITE("neutrino::font as a type") {
    TEST_CASE("a font is unregistered when it goes") {
        neutrino::test::test_application app("font goes");
        font_id gone;
        {
            const font cga = font::create(bios_font::cga_8x8);
            gone = cga;
            CHECK(get_font_properties(gone).line_height == 8);
        }
        CHECK_THROWS_AS((void)get_font_properties(gone), std::runtime_error);
    }

    TEST_CASE("a font moved keeps its font; the one moved from holds none and unregisters nothing") {
        neutrino::test::test_application app("font moved");
        std::optional <font> from = font::create(bios_font::cga_8x8);
        const font_id id = *from;
        const font to = std::move(*from);
        CHECK(static_cast <font_id>(to) == id);
        CHECK_FALSE(static_cast <font_id>(*from).valid());
        from.reset();
        CHECK(get_font_properties(to).line_height == 8);
    }

    TEST_CASE("a font moved onto another: the other's font is unregistered, the moved one kept") {
        neutrino::test::test_application app("font moved onto");
        font onto = font::create(bios_font::cga_8x8);
        std::optional <font> from = font::create(bios_font::vga_8x16);
        const font_id was = onto;
        const font_id kept = *from;
        onto = std::move(*from);
        CHECK_THROWS_AS((void)get_font_properties(was), std::runtime_error);
        CHECK(static_cast <font_id>(onto) == kept);
        from.reset();
        CHECK(get_font_properties(onto).line_height == 16);
    }

    TEST_CASE("a font moved onto itself keeps its font") {
        neutrino::test::test_application app("font moved onto itself");
        font cga = font::create(bios_font::cga_8x8);
        const font_id id = cga;
        font& same = cga;
        cga = std::move(same);
        CHECK(static_cast <font_id>(cga) == id);
        CHECK(get_font_properties(cga).line_height == 8);
    }

    TEST_CASE("a font that goes after the application is torn down has nothing to unregister") {
        std::optional <font> outlives;
        {
            neutrino::test::test_application app("font outlives");
            outlives = font::create(bios_font::cga_8x8);
        }
        CHECK_NOTHROW(outlives.reset());
    }
}

TEST_SUITE("neutrino::font queries") {
    TEST_CASE("properties and glyphs of a registered font") {
        neutrino::test::test_application app("font queries");
        const font vga = font::create(bios_font::vga_8x16);
        const auto props = get_font_properties(vga);
        CHECK(props.line_height == 16);
        CHECK(props.space_advance == 8);

        const auto a = get_glyph_properties(vga, U'A');
        REQUIRE(a.has_value());
        CHECK(a->glyph == 0x41);
        CHECK(a->advance == 8);

        CHECK(get_glyph_properties(vga, U'☺')->glyph == 0x01);
        const auto euro = get_glyph_properties(vga, U'€'); // drawn as the default glyph
        REQUIRE(euro.has_value());
        CHECK(euro->glyph == props.default_glyph);

        CHECK(has_glyph(vga, U'A'));
        CHECK(has_glyph(vga, U'☺'));
        CHECK_FALSE(has_glyph(vga, U'€'));
    }

    TEST_CASE("without a default glyph an unmapped code point has no glyph") {
        neutrino::test::test_application app("font queries no default");
        glyph_atlas_builder <glyph_atlas_format::alpha> b({.default_glyph = '?'});
        b.start_glyph('x', {.advance = 3});
        b.put(0, 0, 255);
        b.end_glyph();
        const font built = font::create(std::move(b).build());
        CHECK(get_glyph_properties(built, U'x')->advance == 3);
        CHECK_FALSE(get_glyph_properties(built, U'y').has_value());
        CHECK_FALSE(has_glyph(built, U'y'));
    }

    TEST_CASE("queries on an unknown font throw: one that went, or an id no font gave") {
        neutrino::test::test_application app("font queries unknown");
        const font_id gone = [] {
            const font cga = font::create(bios_font::cga_8x8);
            return static_cast <font_id>(cga);
        }();
        for (const font_id unknown : {gone, font_id{}}) {
            CHECK_THROWS_AS((void)get_font_properties(unknown), std::runtime_error);
            CHECK_THROWS_AS((void)get_glyph_properties(unknown, U'A'), std::runtime_error);
            CHECK_THROWS_AS((void)has_glyph(unknown, U'A'), std::runtime_error);
        }
    }
}

TEST_SUITE("neutrino::font::create") {
    TEST_CASE("every BIOS font has its height") {
        neutrino::test::test_application app("bios fonts");
        for (const auto [which, height] : {std::pair{bios_font::cga_8x8, 8}, std::pair{bios_font::ega_8x14, 14},
                                           std::pair{bios_font::vga_8x16, 16}}) {
            const font bios = font::create(which);
            CHECK(require_fonts_manager().get(bios).font_props.line_height == height);
        }
    }

    TEST_CASE("every XLIB font: its rows, its baseline, its codes, each glyph's own advance") {
        neutrino::test::test_application app("xlib fonts");
        const struct {
            xlib_font which;
            onyx_font::xlib_face face;
            int rows;
            int baseline;
            bool arrows; // codes 30 and 31, CP437's ▲ and ▼
        } fonts[] = {{xlib_font::tiny4, onyx_font::xlib_face::tiny4, 4, 4, false},
                     {xlib_font::smalthin, onyx_font::xlib_face::smalthin, 6, 5, false},
                     {xlib_font::fixed6x8, onyx_font::xlib_face::fixed6x8, 8, 7, true},
                     {xlib_font::var6x8, onyx_font::xlib_face::var6x8, 8, 7, true},
                     {xlib_font::crisp6x9, onyx_font::xlib_face::crisp6x9, 9, 7, false},
                     {xlib_font::varswisl, onyx_font::xlib_face::varswisl, 9, 7, false},
                     {xlib_font::varswisb, onyx_font::xlib_face::varswisb, 9, 7, false},
                     {xlib_font::modernb, onyx_font::xlib_face::modernb, 10, 8, false},
                     {xlib_font::timpani, onyx_font::xlib_face::timpani, 11, 9, false}};
        for (const auto& f : fonts) {
            CAPTURE(static_cast <int>(f.which));
            const auto& onyx = onyx_font::xlib_font(f.face);
            const font xlib = font::create(f.which);
            const auto props = get_font_properties(xlib);
            CHECK(props.line_height == f.rows);
            CHECK(props.baseline == f.baseline);
            CHECK(has_glyph(xlib, U'▲') == f.arrows);
            CHECK(has_glyph(xlib, U'▼') == f.arrows);
            CHECK_FALSE(has_glyph(xlib, U'é')); // CP437's 130, past every XLIB font
            for (char32_t code = U' '; code <= U'~'; ++code) {
                CAPTURE(static_cast <std::uint32_t>(code));
                const auto& s = onyx.get_spacing(code);
                const auto glyph = get_glyph_properties(xlib, code);
                REQUIRE(glyph.has_value());
                const int ink = onyx.get_glyph(code).width();
                CHECK(glyph->advance == static_cast <float>(s.a_space.value_or(0) + s.b_space.value_or(ink)
                                                            + s.c_space.value_or(0)));
            }
        }
        const font tiny = font::create(xlib_font::tiny4);
        CHECK(get_glyph_properties(tiny, U'H')->advance == 6.0f);
        CHECK(get_glyph_properties(tiny, U'i')->advance == 2.0f);
        const font timpani = font::create(xlib_font::timpani);
        CHECK(get_glyph_properties(timpani, U'H')->advance == 7.0f);
        CHECK_THROWS_AS((void)font::create(static_cast <xlib_font>(9)), std::runtime_error);
    }

    TEST_CASE("FIXED6X8 draws as XLIB drew it: 6 columns a code, its ⌂ inking a seventh") {
        neutrino::test::test_application app("xlib fixed6x8");
        const font fixed = font::create(xlib_font::fixed6x8);
        // Row y of @p mask, '#' for a set bit
        const auto row = [](const bitmask& mask, int y) {
            std::string out;
            for (int x = 0; x < mask.width(); ++x) {
                out += mask.get(x, y) ? '#' : '.';
            }
            return out;
        };
        const bitmask a = text_mask("A", fixed);
        CHECK(a.width() == 6);
        CHECK(a.height() == 8);
        CHECK(row(a, 0) == "..#...");
        CHECK(row(a, 1) == ".#.#..");
        CHECK(row(a, 4) == "#####.");
        CHECK(row(a, 7) == "......");
        // The house moves the pen 6 and inks 7: its last column falls in the next code's cell,
        // here a ' with no ink of its own on that row
        CHECK(get_glyph_properties(fixed, U'⌂')->advance == 6.0f);
        REQUIRE_FALSE(onyx_font::xlib_font(onyx_font::xlib_face::fixed6x8).get_glyph(U'\'').pixel(0, 6));
        const bitmask house = text_mask("⌂'", fixed);
        CHECK(house.width() == 12);
        CHECK(row(house, 6).substr(0, 7) == "#######");
    }

    TEST_CASE("every font of Chen's, Cyest Graph's, GrafX's, SPX's and Pix2's: each value its own font") {
        neutrino::test::test_application app("built-in collections");
        for (int i = 0; i < 34; i++) {
            check_built_in(font::create(static_cast <chen_font>(i)),
                           onyx_font::chen_font(static_cast <onyx_font::chen_face>(i)));
        }
        for (int i = 0; i < 61; i++) {
            check_built_in(font::create(static_cast <cygraph_font>(i)),
                           onyx_font::cygraph_font(static_cast <onyx_font::cygraph_face>(i)));
        }
        for (int i = 0; i < 24; i++) {
            const auto which = static_cast <grafx_font>(i);
            if (which != grafx_font::littn2 && which != grafx_font::hyena) {
                check_built_in(font::create(which), onyx_font::grafx_font(static_cast <onyx_font::grafx_face>(i)));
            }
        }
        for (int i = 0; i < 7; i++) {
            check_built_in(font::create(static_cast <spx_font>(i)),
                           onyx_font::spx_font(static_cast <onyx_font::spx_face>(i)));
        }
        check_built_in(font::create(pix2_font::small_font), onyx_font::pix2_font(onyx_font::pix2_face::small_font));

        // A few by name: Chen's 1616CHN keeps 陳 on 'a', SPX's STOP has its space
        const font chinese = font::create(chen_font::chinese_16x16);
        CHECK(has_glyph(chinese, U'a'));
        CHECK(get_glyph_properties(chinese, U' ')->advance == 16.0f);
        const font stop = font::create(spx_font::stop);
        CHECK(get_font_properties(stop).space_advance == 3);

        CHECK_THROWS_AS((void)font::create(static_cast <chen_font>(34)), std::runtime_error);
        CHECK_THROWS_AS((void)font::create(static_cast <cygraph_font>(61)), std::runtime_error);
        CHECK_THROWS_AS((void)font::create(static_cast <grafx_font>(24)), std::runtime_error);
        CHECK_THROWS_AS((void)font::create(static_cast <spx_font>(7)), std::runtime_error);
        CHECK_THROWS_AS((void)font::create(static_cast <pix2_font>(1)), std::runtime_error);
    }

    TEST_CASE("HYENA's grey levels draw as coverage") {
        const auto coverage = hyena_coverage();
        REQUIRE(coverage.size() == 256);
        CHECK(coverage[0] == 0);
        CHECK(coverage[31] == 0);
        CHECK(coverage[32] == 0);   // grey 0 of 63
        CHECK(coverage[33] == 8);   // grey 2 of 63
        CHECK(coverage[47] == 121); // grey 30 of 63
        CHECK(coverage[63] == 251); // grey 62 of 63
        CHECK(coverage[64] == 0);
        CHECK(coverage[255] == 0);

        neutrino::test::test_application app("hyena");
        const auto& onyx = onyx_font::grafx_font(onyx_font::grafx_face::hyena);
        const font hyena = font::create(grafx_font::hyena);
        CHECK(get_font_properties(hyena).baseline == onyx.get_metrics().ascent);
        CHECK(glyph_mismatches(hyena, onyx, coverage) == 0);
        CHECK(glyph_mismatches(hyena, onyx) > 0); // not opaque ink

        const std::array <std::uint8_t, 3> short_table{};
        CHECK_THROWS_AS((void)convert_bitmap_font(onyx, short_table), std::runtime_error);
    }

    TEST_CASE("LITTN2 is a scalable font at its own 28 pixels") {
        neutrino::test::test_application app("littn2");
        const font littn2 = font::create(grafx_font::littn2);
        const auto& loaded = require_fonts_manager().get(littn2);
        CHECK(loaded.face != nullptr);
        CHECK(loaded.pixel_size == 28.0f);
        const auto props = get_font_properties(littn2);
        CHECK(props.baseline == 21);
        CHECK(props.space_advance == 17);
        CHECK(get_glyph_properties(littn2, U'A')->advance == 18.0f);
        const font twice = littn2.at_size(56.0f);
        CHECK(get_glyph_properties(twice, U'A')->advance == 36.0f);
        CHECK(text_mask("A", littn2).width() == 18);
    }

    TEST_CASE("a font from a glyph atlas takes glyph ids as code points") {
        neutrino::test::test_application app("font code points");
        glyph_atlas_builder <glyph_atlas_format::alpha> b({.default_glyph = '?'});
        b.start_glyph('x');
        b.put(0, 0, 255);
        b.end_glyph();
        b.start_glyph('?');
        b.put(0, 0, 255);
        b.end_glyph();
        const font built = font::create(std::move(b).build());
        const auto& f = require_fonts_manager().get(built);
        CHECK(f.find_glyph(U'x') == 0);
        CHECK(f.find_glyph(U'y') == 1);
    }

    TEST_CASE("a CP437 FON file is detected and loaded") {
        neutrino::test::test_application app("fon cp437");
        const auto data = read_font_file("VGAOEM.FON");
        const font fon = font::create(data);
        const auto& f = require_fonts_manager().get(fon);
        CHECK(f.font_props.line_height > 0);
        CHECK(glyph_of(f, U'A').glyph == 'A');
        CHECK(glyph_of(f, U'░').glyph == 0xB0);
    }

    TEST_CASE("a proportional FON file keeps per-glyph advances") {
        neutrino::test::test_application app("fon proportional");
        const auto data = read_font_file("HELVA.FON");
        const font fon = font::create(data);
        const auto& f = require_fonts_manager().get(fon);
        CHECK(glyph_of(f, U'i').advance < glyph_of(f, U'W').advance);
    }

    TEST_CASE("a registered custom decoder is found by its data") {
        neutrino::test::test_application app("custom font decoder");
        register_font_decoder(std::make_unique <synthetic_decoder>());
        const std::vector <std::uint8_t> data{'N', 'T', 'F', '0', 0, 0};
        const font custom = font::create(data);
        const auto& f = require_fonts_manager().get(custom);
        CHECK(f.glyph_props.size() == 3);
        CHECK(glyph_of(f, U'A').advance == 4);
        CHECK(glyph_of(f, U'Z').glyph == 'B'); // unmapped -> default char
    }

    TEST_CASE("a decoder named explicitly is used without detection") {
        neutrino::test::test_application app("explicit font decoder");
        const synthetic_decoder dec;
        const std::vector <std::uint8_t> data{0, 1, 2, 3};
        const font custom = font::create(data, dec);
        CHECK(require_fonts_manager().get(custom).glyph_props.size() == 3);
    }

    TEST_CASE("failures throw") {
        neutrino::test::test_application app("font failures");
        const std::vector <std::uint8_t> junk{1, 2, 3, 4, 5, 6, 7, 8};
        CHECK_THROWS_AS((void)font::create(junk), std::runtime_error);         // nobody recognises it
        const synthetic_decoder dec;
        CHECK_THROWS_AS((void)font::create(junk, dec, 1), std::runtime_error); // decoder failure, wrapped
        CHECK_THROWS_AS(register_font_decoder(std::unique_ptr <bitmap_font_decoder>{}), std::runtime_error);
    }
}
