//
// File-name patterns. First warlords' test_name_template.cc, unchanged in
// meaning (result_t is name_match, which also carries the folded name), then neutrino's own: the
// name field, full folding, names that are not UTF-8, every kind of part in every place, and the
// builder.
//

#include <doctest/doctest.h>

#include <neutrino/fs/name_pattern.hh>

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

// Names that are not ASCII are spelled in escapes, so they mean the same bytes however the compiler
// reads the source.

using neutrino::name_match;
using neutrino::name_pattern;

TEST_SUITE("neutrino::name_pattern warlords") {
    TEST_CASE("stem only") {
        const auto nt = name_pattern::make().stem("player").build();
        auto result = nt.accept("player");
        REQUIRE(result.has_value());
        CHECK(result->stem == "player");
        CHECK(result->prefix.empty());
        CHECK(result->suffix.empty());
        CHECK(result->extension.empty());
        result = nt.accept("PLAYER");
        REQUIRE(result.has_value());
        CHECK(result->stem == "player");
        CHECK(nt.accept("Player").has_value());
        CHECK_FALSE(nt.accept("players").has_value());
        CHECK_FALSE(nt.accept("play").has_value());
        CHECK_FALSE(nt.accept("").has_value());
    }

    TEST_CASE("stem with extension") {
        const auto nt = name_pattern::make().stem("config").extension("dat").build();
        auto result = nt.accept("config.dat");
        REQUIRE(result.has_value());
        CHECK(result->stem == "config");
        CHECK(result->extension == "dat");
        result = nt.accept("CONFIG.DAT");
        REQUIRE(result.has_value());
        CHECK(result->extension == "dat");
        CHECK_FALSE(nt.accept("config.txt").has_value());
        CHECK_FALSE(nt.accept("config").has_value());
    }

    TEST_CASE("string prefix") {
        const auto nt = name_pattern::make().prefix("war").stem("lords").build();
        const auto result = nt.accept("warlords");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "war");
        CHECK(result->stem == "lords");
        CHECK_FALSE(nt.accept("lords").has_value());
        CHECK_FALSE(nt.accept("warlord").has_value());
    }

    TEST_CASE("char prefix") {
        const auto nt = name_pattern::make().prefix_char('a').stem("am").extension("pck").build();
        const auto result = nt.accept("aam.pck");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "a");
        CHECK(result->stem == "am");
        CHECK(result->extension == "pck");
        CHECK(nt.accept("Aam.PCK").has_value());
        CHECK_FALSE(nt.accept("bam.pck").has_value());
        CHECK_FALSE(nt.accept("am.pck").has_value());
    }

    TEST_CASE("char_set prefix") {
        const auto nt = name_pattern::make().prefix_char_set("abs").stem("player").build();
        CHECK(nt.accept("aplayer").has_value());
        CHECK(nt.accept("bplayer").has_value());
        CHECK(nt.accept("splayer").has_value());
        CHECK(nt.accept("Aplayer").has_value());
        CHECK_FALSE(nt.accept("cplayer").has_value());
        CHECK_FALSE(nt.accept("player").has_value());
    }

    TEST_CASE("one_of prefix") {
        const auto nt = name_pattern::make().prefix_one_of({"hero", "unit", "army"}).stem("_data").build();
        auto result = nt.accept("hero_data");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "hero");
        result = nt.accept("unit_data");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "unit");
        result = nt.accept("ARMY_DATA");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "army");
        CHECK_FALSE(nt.accept("enemy_data").has_value());
    }

    TEST_CASE("int_range prefix") {
        const auto nt = name_pattern::make().prefix_int_range(0, 23, 2).stem("track").extension("mid").build();
        for (const char* name : {"00track.mid", "23track.mid", "05track.mid"}) {
            const auto result = nt.accept(name);
            REQUIRE(result.has_value());
            CHECK(result->prefix == std::string(name, 2));
        }
        CHECK_FALSE(nt.accept("24track.mid").has_value());
        CHECK_FALSE(nt.accept("99track.mid").has_value());
        CHECK_FALSE(nt.accept("5track.mid").has_value());
        CHECK_FALSE(nt.accept("005track.mid").has_value());
    }

    TEST_CASE("digits prefix") {
        const auto nt = name_pattern::make().prefix_digits(3).stem("file").build();
        auto result = nt.accept("123file");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "123");
        result = nt.accept("000file");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "000");
        CHECK_FALSE(nt.accept("12file").has_value());
        CHECK_FALSE(nt.accept("1234file").has_value());
        CHECK_FALSE(nt.accept("abcfile").has_value());
    }

    TEST_CASE("string suffix") {
        const auto nt = name_pattern::make().stem("map").suffix("_backup").build();
        const auto result = nt.accept("map_backup");
        REQUIRE(result.has_value());
        CHECK(result->stem == "map");
        CHECK(result->suffix == "_backup");
        CHECK_FALSE(nt.accept("map").has_value());
        CHECK_FALSE(nt.accept("map_old").has_value());
    }

    TEST_CASE("char_set suffix") {
        const auto nt = name_pattern::make().stem("diff").suffix_char_set("klw").build();
        const auto result = nt.accept("diffk");
        REQUIRE(result.has_value());
        CHECK(result->suffix == "k");
        CHECK(nt.accept("diffl").has_value());
        CHECK(nt.accept("diffw").has_value());
        CHECK(nt.accept("DIFFK").has_value());
        CHECK_FALSE(nt.accept("diffx").has_value());
        CHECK_FALSE(nt.accept("diff").has_value());
    }

    TEST_CASE("int_range suffix") {
        const auto nt = name_pattern::make().prefix_char('a').stem("am").suffix_int_range(1, 8, 1).extension("pck")
                            .build();
        const auto result = nt.accept("aam1.pck");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "a");
        CHECK(result->stem == "am");
        CHECK(result->suffix == "1");
        CHECK(result->extension == "pck");
        CHECK(nt.accept("aam8.pck").has_value());
        CHECK_FALSE(nt.accept("aam0.pck").has_value());
        CHECK_FALSE(nt.accept("aam9.pck").has_value());
        CHECK_FALSE(nt.accept("aam.pck").has_value());
    }

    TEST_CASE("one_of extension") {
        const auto nt = name_pattern::make().stem("cards").extension_one_of({"crd", "dsc"}).build();
        auto result = nt.accept("cards.crd");
        REQUIRE(result.has_value());
        CHECK(result->extension == "crd");
        result = nt.accept("cards.dsc");
        REQUIRE(result.has_value());
        CHECK(result->extension == "dsc");
        CHECK(nt.accept("CARDS.CRD").has_value());
        CHECK_FALSE(nt.accept("cards.txt").has_value());
        CHECK_FALSE(nt.accept("cards").has_value());
    }

    TEST_CASE("char_set extension") {
        const auto nt = name_pattern::make().stem("data").extension_char_set("123").build();
        CHECK(nt.accept("data.1").has_value());
        CHECK(nt.accept("data.2").has_value());
        CHECK(nt.accept("data.3").has_value());
        CHECK_FALSE(nt.accept("data.4").has_value());
        CHECK_FALSE(nt.accept("data.dat").has_value());
    }

    TEST_CASE("army PCK files pattern") {
        const auto nt = name_pattern::make().prefix_char('a').stem("am").suffix_int_range(1, 8, 1).extension("pck")
                            .build();
        const auto result = nt.accept("aam1.pck");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "a");
        CHECK(result->stem == "am");
        CHECK(result->suffix == "1");
        CHECK(result->extension == "pck");
        CHECK(nt.accept("AAM8.PCK").has_value());
        CHECK_FALSE(nt.accept("bam1.pck").has_value());
        CHECK_FALSE(nt.accept("aam0.pck").has_value());
        CHECK_FALSE(nt.accept("aam9.pck").has_value());
    }

    TEST_CASE("player files pattern") {
        const auto nt = name_pattern::make().prefix_char_set("s012345678").stem("player").build();
        CHECK(nt.accept("0player").has_value());
        CHECK(nt.accept("8player").has_value());
        CHECK(nt.accept("splayer").has_value());
        CHECK(nt.accept("SPLAYER").has_value());
        CHECK_FALSE(nt.accept("9player").has_value());
        CHECK_FALSE(nt.accept("aplayer").has_value());
    }

    TEST_CASE("scenario files pattern") {
        const auto nt = name_pattern::make().stem("scen").suffix_int_range(0, 99, 2).extension("dat").build();
        auto result = nt.accept("scen00.dat");
        REQUIRE(result.has_value());
        CHECK(result->suffix == "00");
        result = nt.accept("scen42.dat");
        REQUIRE(result.has_value());
        CHECK(result->suffix == "42");
        CHECK(nt.accept("SCEN99.DAT").has_value());
        CHECK_FALSE(nt.accept("scen1.dat").has_value());
        CHECK_FALSE(nt.accept("scen100.dat").has_value());
    }

    TEST_CASE("wildcard stem with extension only") {
        const auto nt = name_pattern::make().wildcard_stem().extension("shi").build();
        auto result = nt.accept("erythea.shi");
        REQUIRE(result.has_value());
        CHECK(result->stem == "erythea");
        CHECK(result->extension == "shi");
        CHECK(result->prefix.empty());
        CHECK(result->suffix.empty());
        result = nt.accept("KNIGHT.SHI");
        REQUIRE(result.has_value());
        CHECK(result->stem == "knight");
        result = nt.accept("dark.SHI");
        REQUIRE(result.has_value());
        CHECK(result->stem == "dark");
        CHECK_FALSE(nt.accept("erythea.arm").has_value());
        CHECK_FALSE(nt.accept("erythea").has_value());
    }

    TEST_CASE("wildcard stem with prefix and extension") {
        const auto nt = name_pattern::make().prefix("map_").wildcard_stem().extension("dat").build();
        const auto result = nt.accept("map_forest.dat");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "map_");
        CHECK(result->stem == "forest");
        CHECK(result->extension == "dat");
        CHECK_FALSE(nt.accept("forest.dat").has_value());
    }

    TEST_CASE("wildcard stem with suffix") {
        const auto nt = name_pattern::make().wildcard_stem().suffix_char_set("klw").build();
        auto result = nt.accept("diffk");
        REQUIRE(result.has_value());
        CHECK(result->stem == "diff");
        CHECK(result->suffix == "k");
        result = nt.accept("abcw");
        REQUIRE(result.has_value());
        CHECK(result->stem == "abc");
        CHECK(result->suffix == "w");
    }

    TEST_CASE("wildcard stem: a '.' first is no extension") {
        const auto nt = name_pattern::make().wildcard_stem().extension("dat").build();
        CHECK_FALSE(nt.accept(".dat").has_value());
        const auto result = nt.accept("x.dat");
        REQUIRE(result.has_value());
        CHECK(result->stem == "x");
    }

    TEST_CASE("empty literal stem: \".dat\" has no extension, so it is refused") {
        // warlords left this open ("may or may not match"); its split_ext refuses it, and so does neutrino
        const auto nt = name_pattern::make().stem("").extension("dat").build();
        CHECK_FALSE(nt.accept(".dat").has_value());
    }

    TEST_CASE("name_match comparison") {
        const name_match a{"prestemsuf.ext", "pre", "stem", "suf", "ext"};
        const name_match b{"prestemsuf.ext", "pre", "stem", "suf", "ext"};
        const name_match c{"prestemsuf.ext", "x", "stem", "suf", "ext"};
        CHECK(a == b);
        CHECK(a != c);
    }

    TEST_CASE("name_match hash") {
        const name_match a{"prestemsuf.ext", "pre", "stem", "suf", "ext"};
        const name_match b{"prestemsuf.ext", "pre", "stem", "suf", "ext"};
        const name_match c{"prestemsuf.ext", "x", "stem", "suf", "ext"};
        const std::hash <name_match> hasher;
        CHECK(hasher(a) == hasher(b));
        CHECK(hasher(a) != hasher(c));
    }
}

TEST_SUITE("neutrino::name_pattern") {
    TEST_CASE("the name is the whole name, folded, extension included") {
        const auto pattern = name_pattern::make().prefix_char('a').stem("am").suffix_digits(1).build();
        const auto result = pattern.accept("AAM1.PCK");
        REQUIRE(result.has_value());
        CHECK(result->name == "aam1.pck");
        CHECK(result->extension == "pck");
    }

    TEST_CASE("names and literals get full folding, with no normalisation") {
        // "\xC3\x9F" is ß and "\xE1\xBA\x9E" is ẞ, both folding to "ss"; "\xC3\x89" is É
        const auto street = name_pattern::make().stem("STRA\xC3\x9F" "E").build();
        CHECK(street.accept("strasse").has_value());
        CHECK(street.accept("STRA\xE1\xBA\x9E" "E").has_value());
        const auto any_e = name_pattern::make().wildcard_stem().extension("\xC3\x89").build();
        const auto result = any_e.accept("caf\xC3\x89.\xC3\x89");
        REQUIRE(result.has_value());
        CHECK(result->stem == "caf\xC3\xA9");
        CHECK(result->extension == "\xC3\xA9");
        // e + a combining acute (U+0301) is not the precomposed é
        CHECK_FALSE(name_pattern::make().stem("caf\xC3\xA9").build().accept("cafe\xCC\x81").has_value());
    }

    TEST_CASE("literals, sets and options are folded in every place") {
        CHECK(name_pattern::make().prefix("WAR").stem("Lords").build().accept("warlords").has_value());
        CHECK(name_pattern::make().prefix_char_set("ABS").stem("player").build().accept("bplayer").has_value());
        CHECK(name_pattern::make().prefix_one_of({"HERO"}).stem("x").build().accept("herox").has_value());
        CHECK(name_pattern::make().stem("map").suffix("_BAK").build().accept("map_bak").has_value());
        CHECK(name_pattern::make().stem("diff").suffix_char_set("KLW").build().accept("diffl").has_value());
        CHECK(name_pattern::make().stem("snd").suffix_one_of({"_HI"}).build().accept("snd_hi").has_value());
        CHECK(name_pattern::make().stem("cfg").extension("DAT").build().accept("cfg.dat").has_value());
        CHECK(name_pattern::make().stem("data").extension_char_set("XY").build().accept("data.y").has_value());
        CHECK(name_pattern::make().stem("cards").extension_one_of({"CRD"}).build().accept("cards.crd").has_value());
    }

    TEST_CASE("a name that is not UTF-8 folds byte by byte and still matches") {
        const auto result = name_pattern::make().wildcard_stem().extension("dat").build().accept("\x81" "ABC.DAT");
        REQUIRE(result.has_value());
        CHECK(result->name == "\x81" "abc.dat");
        CHECK(result->stem == "\x81" "abc");
        CHECK(name_pattern::make().prefix("\x81").stem("abc").build().accept("\x81" "ABC").has_value());
    }

    TEST_CASE("a single character and the characters of a set must be ASCII: they match one byte") {
        CHECK_THROWS_AS(name_pattern::make().prefix_char('\x81'), std::invalid_argument);
        CHECK_THROWS_AS(name_pattern::make().suffix_char('\xC3'), std::invalid_argument);
        CHECK_THROWS_WITH_AS(name_pattern::make().extension_char('\xFF'),
                             doctest::Contains("extension_char takes an ASCII character; got the byte 255"),
                             std::invalid_argument);
        CHECK_THROWS_WITH_AS(name_pattern::make().prefix_char_set("ab\xC3\xA9"),
                             doctest::Contains("prefix_char_set takes ASCII characters only"), std::invalid_argument);
        CHECK_THROWS_AS(name_pattern::make().suffix_char_set("\xC3\xA9"), std::invalid_argument);
        CHECK_THROWS_AS(name_pattern::make().extension_char_set("x\x81"), std::invalid_argument);
        // A non-ASCII character is matched whole by a literal or one_of, and folded: "É" is "é"
        CHECK_FALSE(name_pattern::make().stem("caf").suffix_one_of({"\xC3\xA9"}).build().accept("caf\xC3").has_value());
        CHECK(name_pattern::make().stem("caf").suffix_one_of({"\xC3\xA9"}).build().accept("CAF\xC3\x89").has_value());
        CHECK(name_pattern::make().prefix_char('\x7F').stem("x").build().accept("\x7F" "x").has_value()); // last ASCII
        CHECK(name_pattern::make().prefix_char_set("").stem("x").build().accept("ax") == std::nullopt);
    }

    TEST_CASE("a single character is lower-cased only if it is an ASCII letter") {
        CHECK(name_pattern::make().prefix_char('A').stem("am").build().accept("aam").has_value());
        CHECK(name_pattern::make().prefix_char('_').stem("am").build().accept("_am").has_value());
        CHECK(name_pattern::make().stem("am").suffix_char('Z').build().accept("AMZ").has_value());
        CHECK(name_pattern::make().stem("am").extension_char('X').build().accept("am.x").has_value());
    }

    TEST_CASE("the extension is after the last '.'; a '.' last means none") {
        const auto any = name_pattern::make().wildcard_stem().build();
        auto result = any.accept("archive.tar.gz");
        REQUIRE(result.has_value());
        CHECK(result->stem == "archive.tar");
        CHECK(result->extension == "gz");
        result = any.accept("readme.");
        REQUIRE(result.has_value());
        CHECK(result->stem == "readme.");
        CHECK(result->extension.empty());
        result = any.accept(".hidden");
        REQUIRE(result.has_value());
        CHECK(result->stem == ".hidden");
        CHECK(result->extension.empty());
        CHECK_FALSE(name_pattern::make().stem("readme").extension("").build().accept("readme.").has_value());
    }

    TEST_CASE("the extension part must match the extension whole") {
        const auto nt = name_pattern::make().stem("map").extension_digits(2).build();
        CHECK(nt.accept("map.01").has_value());
        CHECK_FALSE(nt.accept("map.012").has_value());
        CHECK_FALSE(nt.accept("map.1").has_value());
        const auto range = name_pattern::make().stem("save").extension_int_range(1, 10, 3).build();
        CHECK(range.accept("save.010").has_value());
        CHECK_FALSE(range.accept("save.011").has_value());
        CHECK_FALSE(range.accept("save.000").has_value());
        const auto one = name_pattern::make().stem("snd").extension_one_of({"v", "voc"}).build();
        CHECK(one.accept("snd.voc").has_value());
        CHECK(one.accept("snd.v").has_value());
        CHECK_FALSE(one.accept("snd.vo").has_value());
    }

    TEST_CASE("one of several literals: the longest that fits wins, with no step back") {
        auto result = name_pattern::make().prefix_one_of({"a", "ab", "abc"}).wildcard_stem().build().accept("abcd");
        REQUIRE(result.has_value());
        CHECK(result->prefix == "abc");
        CHECK(result->stem == "d");
        // the longest, "ab", leaves "x" for a stem that wants "bx": refused, as in warlords
        CHECK_FALSE(name_pattern::make().prefix_one_of({"a", "ab"}).stem("bx").build().accept("abx").has_value());
        CHECK_FALSE(name_pattern::make().prefix_one_of({""}).stem("x").build().accept("x").has_value());
        result = name_pattern::make().stem("snd").suffix_one_of({"_LO", "_HI"}).build().accept("SND_hi");
        REQUIRE(result.has_value());
        CHECK(result->suffix == "_hi");
    }

    TEST_CASE("a wildcard stem is greedy: the suffix is tried from the right end") {
        auto result = name_pattern::make().wildcard_stem().suffix_char_set("k").build().accept("abkk");
        REQUIRE(result.has_value());
        CHECK(result->stem == "abk");
        CHECK(result->suffix == "k");
        result = name_pattern::make().prefix("a").wildcard_stem().suffix_digits(1).build().accept("a7");
        REQUIRE(result.has_value());
        CHECK(result->stem.empty());
        CHECK(result->suffix == "7");
        result = name_pattern::make().wildcard_stem().suffix("x").build().accept("x");
        REQUIRE(result.has_value());
        CHECK(result->stem.empty());
        result = name_pattern::make().wildcard_stem().suffix_one_of({"k", "kk"}).build().accept("abkk");
        REQUIRE(result.has_value());
        CHECK(result->stem == "abk");
        CHECK(result->suffix == "k");
        CHECK_FALSE(name_pattern::make().wildcard_stem().suffix("ab").build().accept("xabc").has_value());
        CHECK_FALSE(name_pattern::make().prefix("ab").wildcard_stem().suffix("b").build().accept("ab").has_value());
        CHECK_FALSE(name_pattern::make().wildcard_stem().suffix("z").build().accept("abc").has_value());
    }

    TEST_CASE("digit counts: none matches nothing, a negative count never matches") {
        auto result = name_pattern::make().stem("x").suffix_digits(0).build().accept("x");
        REQUIRE(result.has_value());
        CHECK(result->suffix.empty());
        CHECK_FALSE(name_pattern::make().stem("x").suffix_digits(-1).build().accept("x").has_value());
        CHECK_FALSE(name_pattern::make().stem("x").suffix_int_range(0, 9, 0).build().accept("x").has_value());
        CHECK_FALSE(name_pattern::make().stem("x").suffix_int_range(0, 9, -1).build().accept("x").has_value());
        CHECK_FALSE(name_pattern::make().prefix_int_range(0, 2147483647, 10).stem("x").build()
                        .accept("9999999999x").has_value());
        CHECK(name_pattern::make().prefix_int_range(0, 2147483647, 10).stem("x").build()
                  .accept("2147483647x").has_value());
    }

    TEST_CASE("a part set again replaces it; clear_ drops it; stem() ends a wildcard") {
        auto builder = name_pattern::make();
        builder.prefix("a").prefix_char('b').suffix("1").suffix_digits(2).extension("x").extension_char('y');
        CHECK_FALSE(builder.build().accept("bstem12.y").has_value());
        builder.stem("stem");
        CHECK(builder.build().accept("bstem12.y").has_value());
        builder.wildcard_stem();
        CHECK(builder.build().accept("banything12.y").has_value());
        builder.stem("stem");
        CHECK_FALSE(builder.build().accept("banything12.y").has_value());
        builder.clear_prefix().clear_suffix().clear_extension();
        const auto result = builder.build().accept("STEM.any");
        REQUIRE(result.has_value());
        CHECK(result->extension == "any");
        CHECK_FALSE(builder.build().accept("bstem12.y").has_value());
    }

    TEST_CASE("build() keeps the builder; build() on a temporary moves from it") {
        auto builder = name_pattern::make();
        builder.stem("one");
        const auto first = builder.build();
        builder.stem("two");
        const auto second = builder.build();
        CHECK(first.accept("one").has_value());
        CHECK_FALSE(first.accept("two").has_value());
        CHECK(second.accept("two").has_value());
        const auto moved = std::move(builder).build();
        CHECK(moved.accept("two").has_value());
    }

    TEST_CASE("patterns are copyable; only make() gives a builder") {
        CHECK(std::is_copy_constructible_v <name_pattern>);
        CHECK_FALSE(std::is_default_constructible_v <name_pattern>);
        CHECK_FALSE(std::is_default_constructible_v <name_pattern::builder>);
        const auto nt = name_pattern::make().stem("a").build();
        const auto copy = nt;
        CHECK(copy.accept("A").has_value());
    }

    TEST_CASE("name_match orders by name first") {
        const name_match a{"a1", "z", "", "", ""};
        const name_match b{"b1", "a", "", "", ""};
        CHECK(a < b);
        const name_match c{"b1", "b", "", "", ""};
        CHECK(b < c);
        CHECK(std::hash <name_match>{}(b) != std::hash <name_match>{}(c));
    }
}
