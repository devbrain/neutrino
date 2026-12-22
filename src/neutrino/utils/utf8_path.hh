//
// Created by igor on 20/12/2026.
//

#pragma once

/**
 * @file utf8_path.hh
 * @brief Paths to and from UTF-8 text.
 *
 * Text in neutrino is UTF-8: SDL's file names, the XML of a TMX world, messages. A path's narrow
 * string() and its constructor from a char string use the native narrow encoding instead. On
 * Windows that is the process code page: UTF-8 in an executable neutrino's CMake gives its
 * manifest (MSVC or clang-cl; Windows 10 version 1903 or later), else the ANSI code page, which
 * garbles non-ASCII names (and MSVC throws on characters the code page lacks). The engine does not
 * count on the first: paths cross to and from text through these two.
 */

#include <filesystem>
#include <string>
#include <string_view>

namespace neutrino::utils {
    /// @brief @p path as UTF-8 text.
    [[nodiscard]] inline std::string path_to_utf8(const std::filesystem::path& path) {
        const std::u8string utf8 = path.u8string();
        return {utf8.begin(), utf8.end()};
    }

    /// @brief The path UTF-8 text @p utf8 names.
    [[nodiscard]] inline std::filesystem::path path_from_utf8(std::string_view utf8) {
        return std::filesystem::path(
            std::u8string_view(reinterpret_cast <const char8_t*>(utf8.data()), utf8.size()));
    }
}
