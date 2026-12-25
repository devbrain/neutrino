#include <doctest/doctest.h>

#include "utils/encoding.hh"
#include <neutrino/video/image/image.hh>

#include <chrono>
#include <filesystem>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

// Names are spelled in escapes, so they mean the same bytes however the compiler reads the
// source. A hex escape takes every hex digit after it, so a letter A-F right after one starts a
// new literal ("\xC3\x9F" "E").
//
// Paths: text is UTF-8. On Windows a path's narrow encoding is the process code page: UTF-8 in an
// executable neutrino's CMake gives its manifest (MSVC or clang-cl; Windows 10 version 1903 or
// later), as this one, the ANSI code page elsewhere. The names mix Cyrillic and Greek, which no
// single ANSI code page holds, so there a crossing through the narrow encoding fails; the
// engine's conversions do not cross it, so they hold either way. (On Linux the narrow encoding
// is UTF-8.) Most names are spelled with escapes ("файл_λ.bmp", "каталог_λ"), which mean the same
// characters however the compiler reads the source; the narrow-string case spells its name out,
// as a game would.

namespace {
    using neutrino::utils::filename_to_lower;
    using neutrino::utils::path_from_utf8;
    using neutrino::utils::path_to_utf8;
    using neutrino::utils::utf8_casefold;
    using neutrino::utils::utf8_to_lower;
    using neutrino::utils::utf8_to_wchar;
    using neutrino::utils::wchar_to_utf8;

    const auto& file_name = u8"\u0444\u0430\u0439\u043B_\u03BB.bmp";

    std::string utf8_of(const char8_t* begin, const char8_t* end) {
        return {begin, end};
    }

    constexpr auto replacement = static_cast <wchar_t>(0xFFFD);

    // Lone surrogates: a high one at the end, a low one, a high one before a letter, a low one
    // before a high one.
    const std::wstring lone_high{L'A', static_cast <wchar_t>(0xD800)};
    const std::wstring lone_low{L'A', static_cast <wchar_t>(0xDC00)};
    const std::wstring high_then_letter{static_cast <wchar_t>(0xDBFF), L'B'};
    const std::wstring low_then_high{static_cast <wchar_t>(0xDC00), static_cast <wchar_t>(0xD800)};
}

TEST_SUITE("neutrino::utils encoding") {
    TEST_CASE("valid UTF-8 gets utf8proc's full case folding") {
        CHECK(utf8_casefold("WAR2.PAL") == "war2.pal");
        CHECK(utf8_casefold("STRA\xE1\xBA\x9E" "E.PCK") == "strasse.pck");               // ẞ
        CHECK(utf8_casefold("STRA\xC3\x9F" "E") == "strasse");                           // ß
        CHECK(utf8_casefold("\xD0\x98\xD0\x93\xD0\xA0\xD0\x90.PNG")
              == "\xD0\xB8\xD0\xB3\xD1\x80\xD0\xB0.png");                                  // ИГРА, игра
    }

    TEST_CASE("folding does not normalise") {
        CHECK(utf8_casefold("\xC3\x89") == "\xC3\xA9");                                  // É, é
        CHECK(utf8_casefold("E\xCC\x81") == "e\xCC\x81");                                // E + accent
        CHECK(utf8_casefold("\xC3\x89") != utf8_casefold("E\xCC\x81"));
    }

    TEST_CASE("a name that is not valid UTF-8 folds byte by byte, ASCII letters only") {
        CHECK(utf8_casefold("\x8E.DAT") == "\x8E.dat");                                  // DOS Ä
        CHECK(utf8_casefold("\x99.DAT") == "\x99.dat");                                  // DOS Ö
        CHECK(utf8_casefold("\x8E.DAT") != utf8_casefold("\x99.DAT"));
        CHECK(utf8_casefold("WAR\xFF.PAL") == "war\xFF.pal");
        CHECK(utf8_casefold("\xC0\xAF" "A") == "\xC0\xAF" "a");                          // overlong '/'
        CHECK(utf8_casefold("\xC3\x89\xFF") == "\xC3\x89\xFF");                          // É stays É
    }

    TEST_CASE("a lone surrogate's three-byte form folds byte by byte (F30)") {
        CHECK(utf8_casefold("\xED\xA0\x80X.DAT") == "\xED\xA0\x80x.dat");
    }

    TEST_CASE("the empty name folds to the empty name; a NUL byte stays") {
        CHECK(utf8_casefold("").empty());
        CHECK(utf8_casefold(std::string_view("A\0B", 3)) == std::string_view("a\0b", 3));
        CHECK(utf8_casefold(std::string_view("\xFF\0B", 3)) == std::string_view("\xFF\0b", 3));
    }

    TEST_CASE("utf8_to_lower folds as utf8_casefold") {
        CHECK(utf8_to_lower("STRA\xC3\x9F" "E") == "strasse");
        CHECK(utf8_to_lower("\x8E.DAT") == "\x8E.dat");
    }

    TEST_CASE("wide strings convert to UTF-8") {
        CHECK(wchar_to_utf8(L"").empty());
        CHECK(wchar_to_utf8(L"WAR2.PAL") == "WAR2.PAL");
        CHECK(wchar_to_utf8(L"\x0418\x0413\x0420\x0410") == "\xD0\x98\xD0\x93\xD0\xA0\xD0\x90");
        CHECK(wchar_to_utf8(L"\U0001F600") == "\xF0\x9F\x98\x80");                        // a pair on Windows
    }

    TEST_CASE("a lone surrogate keeps its three-byte form, so names stay apart (F30)") {
        CHECK(wchar_to_utf8(lone_high) == "A\xED\xA0\x80");
        CHECK(wchar_to_utf8(lone_low) == "A\xED\xB0\x80");
        CHECK(wchar_to_utf8(high_then_letter) == "\xED\xAF\xBF" "B");
        CHECK(wchar_to_utf8(low_then_high) == "\xED\xB0\x80\xED\xA0\x80");
        CHECK(wchar_to_utf8(lone_high) != wchar_to_utf8(lone_low));
    }

    TEST_CASE("a wide value that is no code point becomes U+FFFD") {
        if constexpr (sizeof(wchar_t) == 4) {
            CHECK(wchar_to_utf8(std::wstring(1, std::numeric_limits <wchar_t>::max())) == "\xEF\xBF\xBD");
            CHECK(wchar_to_utf8(std::wstring(1, std::numeric_limits <wchar_t>::min())) == "\xEF\xBF\xBD");
        }
    }

    TEST_CASE("what wchar_to_utf8 writes converts back unchanged") {
        for (const std::wstring& text : {std::wstring(L"WAR2.PAL"), std::wstring(L"\x0418\x0413\x0420\x0410"),
                                         std::wstring(L"\U0001F600"), lone_high, lone_low, high_then_letter,
                                         low_then_high, std::wstring()}) {
            CHECK(utf8_to_wchar(wchar_to_utf8(text)) == text);
        }
    }

    TEST_CASE("bytes that are not UTF-8 become U+FFFD, one per byte") {
        CHECK(utf8_to_wchar("\x8E") == std::wstring{replacement});
        CHECK(utf8_to_wchar("A\xFF" "B") == std::wstring{L'A', replacement, L'B'});
        CHECK(utf8_to_wchar("\xED\xA0") == std::wstring{replacement, replacement});      // cut short
    }

    TEST_CASE("path_to_utf8 gives the whole path, a lone surrogate or bytes that are not UTF-8 kept") {
        const std::string separator(1, static_cast <char>(std::filesystem::path::preferred_separator));
        CHECK(path_to_utf8(std::filesystem::path("PICS") / "WAR2.PAL") == "PICS" + separator + "WAR2.PAL");
        CHECK(path_to_utf8(path_from_utf8("\xD0\x98\xD0\x93\xD0\xA0\xD0\x90.PNG"))
              == "\xD0\x98\xD0\x93\xD0\xA0\xD0\x90.PNG");
        CHECK(path_to_utf8(std::filesystem::path()).empty());
        if constexpr (std::is_same_v <std::filesystem::path::value_type, char>) {
            CHECK(path_to_utf8(std::filesystem::path("PICS/\x8E.DAT")) == "PICS/\x8E.DAT");
        } else {
            CHECK(path_to_utf8(std::filesystem::path(lone_high)) == "A\xED\xA0\x80");
        }
    }

    TEST_CASE("filename_to_lower folds the file name of a path") {
        CHECK(filename_to_lower(std::filesystem::path("PICS") / "WAR2.PAL") == "war2.pal");
        CHECK(filename_to_lower(path_from_utf8("PICS/\xD0\x98\xD0\x93\xD0\xA0\xD0\x90.PNG"))
              == "\xD0\xB8\xD0\xB3\xD1\x80\xD0\xB0.png");
        CHECK(filename_to_lower(std::filesystem::path("PICS/")).empty());
        if constexpr (std::is_same_v <std::filesystem::path::value_type, char>) {
            // POSIX: the name's own bytes, UTF-8 or not.
            CHECK(filename_to_lower(std::filesystem::path("PICS/\x8E.DAT")) == "\x8E.dat");
        } else {
            // Windows: a lone surrogate in its three-byte form.
            CHECK(filename_to_lower(std::filesystem::path(lone_high)) == "a\xED\xA0\x80");
        }
    }

    TEST_CASE("a path and its UTF-8 text convert both ways") {
        const std::string text = utf8_of(std::begin(file_name), std::end(file_name) - 1);
        const std::filesystem::path path(file_name);
        CHECK(path_to_utf8(path) == text);
        CHECK(path_from_utf8(text) == path);
        const std::filesystem::path nested =
            std::filesystem::path(u8"\u043A\u0430\u0442\u0430\u043B\u043E\u0433_\u03BB") / path;
        CHECK(path_from_utf8(path_to_utf8(nested)) == nested);
    }

    TEST_CASE("save_bmp writes to a non-ASCII file name") {
        const std::filesystem::path dir = std::filesystem::temp_directory_path() /
            ("neutrino_utf8_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(dir);
        const std::filesystem::path file = dir / std::filesystem::path(file_name);

        const auto img = neutrino::image::create_rgb(2, 2, neutrino::pixel_format::RGBA8888);
        REQUIRE(img.has_value());
        neutrino::save_bmp(*img, file);
        CHECK(std::filesystem::is_regular_file(file));

        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    TEST_CASE("a narrow string is UTF-8 in a path, a literal too") {
        // neutrino's CMake makes it so on Windows: MSVC stores the literal as UTF-8 (/utf-8), and the
        // program's code page, which std::filesystem reads narrow strings in, is UTF-8 (the manifest).
        // Elsewhere it is so already. The escape tells /utf-8 is there: without it, MSVC stores the
        // literal in the build machine's ANSI code page, where λ is '?' or one byte; a name spelled out
        // in UTF-8 bytes can pass through a single-byte code page unchanged, so the spelled-out check
        // below cannot tell.
        static_assert(std::string_view("\u03BB") == "\xCE\xBB", "narrow literals must be UTF-8 (MSVC: /utf-8)");
        const std::string text = utf8_of(std::begin(file_name), std::end(file_name) - 1);
        CHECK(std::filesystem::path(text) == std::filesystem::path(file_name));
        CHECK(std::filesystem::path(file_name).string() == text);
        CHECK(std::filesystem::path("файл_λ.bmp") == std::filesystem::path(file_name));
    }

    TEST_CASE("path_from_utf8 names again what path_to_utf8 gave, lone surrogates and bytes not UTF-8 too") {
        const std::filesystem::path plain = std::filesystem::path("PICS") / "WAR2.PAL";
        CHECK(path_from_utf8(path_to_utf8(plain)) == plain);
        CHECK(path_from_utf8("").empty());
        if constexpr (std::is_same_v <std::filesystem::path::value_type, char>) {
            const std::filesystem::path dos("PICS/\x8E.DAT");
            CHECK(path_from_utf8(path_to_utf8(dos)) == dos);
            CHECK(path_from_utf8("PICS/\x8E.DAT") == dos);
        } else {
            const std::filesystem::path lone(lone_high);
            CHECK(path_from_utf8(path_to_utf8(lone)) == lone);
            CHECK(path_from_utf8("\x8E") == std::filesystem::path(std::wstring{replacement}));
        }
    }
}
