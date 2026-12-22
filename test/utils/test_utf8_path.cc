#include <doctest/doctest.h>

#include <utils/utf8_path.hh>
#include <neutrino/video/image/image.hh>

#include <chrono>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

// Text is UTF-8. On Windows a path's narrow encoding is the process code page: UTF-8 in an
// executable neutrino's CMake gives its manifest (MSVC or clang-cl; Windows 10 version 1903 or
// later), as this one, the ANSI code page elsewhere. The names mix Cyrillic and Greek, which no
// single ANSI code page holds, so there a crossing through the narrow encoding fails; the
// engine's conversions do not cross it, so they hold either way. (On Linux the narrow encoding
// is UTF-8.) Most names are spelled with escapes ("файл_λ.bmp", "каталог_λ"), which mean the same
// characters however the compiler reads the source; the narrow-string case spells its name out,
// as a game would.

namespace {
    const auto& file_name = u8"\u0444\u0430\u0439\u043B_\u03BB.bmp";

    std::string utf8_of(const char8_t* begin, const char8_t* end) {
        return {begin, end};
    }
}

TEST_SUITE("neutrino::utils utf8 paths") {
    TEST_CASE("a path and its UTF-8 text convert both ways") {
        const std::string text = utf8_of(std::begin(file_name), std::end(file_name) - 1);
        const std::filesystem::path path(file_name);
        CHECK(neutrino::utils::path_to_utf8(path) == text);
        CHECK(neutrino::utils::path_from_utf8(text) == path);
        const std::filesystem::path nested = std::filesystem::path(u8"\u043A\u0430\u0442\u0430\u043B\u043E\u0433_\u03BB") / path;
        CHECK(neutrino::utils::path_from_utf8(neutrino::utils::path_to_utf8(nested)) == nested);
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
}
