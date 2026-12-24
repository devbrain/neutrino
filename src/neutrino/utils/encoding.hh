//
// Created by igor on 24/12/2026.
//

#pragma once

/**
 * @file encoding.hh
 * @brief Text encodings: paths and wide strings to and from UTF-8, and the DOS file layer's case
 * folding (docs/fs.md §4.1).
 *
 * Text in neutrino is UTF-8: SDL's file names, the XML of a TMX world, messages. A path's narrow
 * string() and its constructor from a char string use the native narrow encoding instead. On
 * Windows that is the process code page: UTF-8 in an executable neutrino's CMake gives its
 * manifest (MSVC or clang-cl; Windows 10 version 1903 or later), else the ANSI code page, which
 * garbles non-ASCII names (and MSVC throws on characters the code page lacks). The engine does not
 * count on the first: paths cross to and from text through path_to_utf8() and path_from_utf8().
 *
 * A wide string is UTF-16 on Windows and UTF-32 elsewhere. A Windows file name may hold a lone
 * surrogate, which is no character: it is written in its three-byte form (as WTF-8 does), so the
 * name stays unique and opens again (fs.md F30). That form is not valid UTF-8, so it folds byte
 * by byte.
 */

#include <filesystem>
#include <string>
#include <string_view>

namespace neutrino::utils {
    /// @brief @p wstr as UTF-8. A surrogate pair becomes its character; a lone surrogate keeps its
    /// three-byte form; a value that is no code point becomes U+FFFD.
    [[nodiscard]] std::string wchar_to_utf8(std::wstring_view wstr);

    /// @brief UTF-8 @p utf8 as a wide string. The three-byte form of a lone surrogate gives the
    /// surrogate back, so text wchar_to_utf8() wrote converts back unchanged; any other byte that
    /// is not UTF-8 becomes U+FFFD.
    [[nodiscard]] std::wstring utf8_to_wchar(std::string_view utf8);

    /// @brief @p path as UTF-8 text: its own bytes on POSIX (UTF-8 or not), wchar_to_utf8() of it
    /// on Windows, so a lone surrogate keeps its three-byte form. Nothing throws.
    [[nodiscard]] std::string path_to_utf8(const std::filesystem::path& path);

    /// @brief The path UTF-8 text @p utf8 names: the bytes themselves on POSIX, utf8_to_wchar() of
    /// them on Windows, so what path_to_utf8() gave names the same path again. There a byte that is
    /// not UTF-8 becomes U+FFFD.
    [[nodiscard]] std::filesystem::path path_from_utf8(std::string_view utf8);

    /// @brief @p s case folded (fs.md §4.1). Valid UTF-8 gets utf8proc's full case folding ("ẞ"
    /// gives "ss") and no normalisation; anything else, byte by byte: A-Z become a-z, every other
    /// byte stays.
    [[nodiscard]] std::string utf8_casefold(std::string_view s);

    /// @brief The same as utf8_casefold().
    [[nodiscard]] std::string utf8_to_lower(std::string_view s);

    /// @brief The file name of @p p (its last part) as UTF-8, case folded: path_to_utf8() of it.
    [[nodiscard]] std::string filename_to_lower(const std::filesystem::path& p);
}
