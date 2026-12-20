#include <doctest/doctest.h>

#include <utils/utf8_path.hh>
#include <neutrino/video/image/image.hh>

#include <chrono>
#include <filesystem>
#include <iterator>
#include <string>
#include <system_error>

// Text is UTF-8; on Windows a path's narrow encoding is the ANSI code page. The names mix
// Cyrillic and Greek, which no single ANSI code page holds, so a crossing through the narrow
// encoding fails there. (On Linux the narrow encoding is already UTF-8.) They are spelled with
// escapes ("файл_λ.bmp", "каталог_λ"), which mean the same characters however the compiler
// reads the source: MSVC reads a file without a BOM in the ANSI code page unless given /utf-8.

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
}
