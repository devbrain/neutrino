//
// Created by igor on 20/12/2026.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <neutrino/neutrino_export.h>

/**
 * @file
 * @brief The player's own files: settings, saves, high scores.
 *
 * Each platform keeps them somewhere of its own: a folder under the user's profile on a
 * desktop, a save-data device on a console. (On the web they outlive the page only when SDL is
 * built with SDL_EMSCRIPTEN_PERSISTENT_PATH, which mounts the browser's storage; without it
 * they live in memory.) The engine opens the place for the game at ready() and closes it after
 * teardown(), when application_config::organization and application_name are both set; they
 * name it, and the desktop folder is `<organization>/<application_name>` under the user's data
 * folder (application.hh says what the names may hold). When the platform refuses to open it,
 * that is logged and user_storage_ready() stays false.
 *
 * The storage may not be ready at once: on some platforms the system first asks the player
 * which user is playing. A game polls user_storage_ready() and reads and writes once it says
 * so; the frame loop runs meanwhile. On a desktop it is ready from the start.
 *
 * Paths are relative to the storage, in any number of folders ("saves/slot1.sav"), and may not
 * hold "." or ".."; '/' goes between the parts on every platform. A write makes the folders on
 * the way. A path reaches the platform as UTF-8, converted from its own encoding. Narrow strings
 * are UTF-8 in a path, a literal too: `std::filesystem::path("сохранение.sav")` and a path made
 * from the engine's UTF-8 text name the right file, and string() gives UTF-8 back. Outside Windows
 * that is so already. On Windows neutrino's CMake makes it so for an executable that links neutrino
 * directly or through PUBLIC links, built with MSVC or clang-cl: the compiler stores literals as
 * UTF-8 (MSVC is given /utf-8), and the program runs with UTF-8 as its code page (a manifest, which
 * Windows 10 version 1903 and later read). Otherwise on Windows (older Windows, MinGW, an
 * executable that reaches neutrino only through a PRIVATE link) narrow strings are read in the
 * ANSI code page. The names list_user_files() gives are paths too.
 *
 * A missing file is a normal case (the first run): read_user_file() gives nullopt for it, and
 * says nothing; so does list_user_files() for a missing folder, and so do both for a path the
 * platform cannot look at, which they cannot tell from a missing one. Any other failure (a
 * folder where a file is read, a write the platform refuses) is logged, and the call reports
 * it (nullopt, false, an empty list), so a game can say "the save failed" and go on.
 *
 * Writes reach the platform's storage for sure when it is closed: commit_user_storage() closes
 * and opens it again, and the engine closes it when the application quits. On a desktop each
 * write is on disk at once anyway.
 *
 * Each call needs a running application, from ready() until teardown(), and the two names in
 * application_config; reads and writes also need user_storage_ready(). These are the game's
 * errors and fail ENFORCE, as does a path that is empty, absolute, holds "." or "..", or holds
 * '\' in a name (outside Windows, where it is a separator): SDL's storage refuses it. The calls
 * are the main thread's, as the rest of the engine's are.
 */

namespace neutrino {
    /// @brief Can the game read and write its files now?
    [[nodiscard]] NEUTRINO_EXPORT bool user_storage_ready();

    /// @brief The bytes of the file at @p path; nullopt when there is none, or (logged) when it
    ///        cannot be read.
    [[nodiscard]] NEUTRINO_EXPORT std::optional <std::vector <std::uint8_t>>
    read_user_file(const std::filesystem::path& path);

    /// @brief The file at @p path as text, its bytes unchanged (UTF-8 by convention); nullopt
    ///        when there is none, or (logged) when it cannot be read.
    [[nodiscard]] NEUTRINO_EXPORT std::optional <std::string> read_user_text(const std::filesystem::path& path);

    /// @brief Write @p bytes as the file at @p path, replacing it, and make the folders on the
    ///        way. False, logged, when it fails.
    [[nodiscard]] NEUTRINO_EXPORT bool write_user_file(const std::filesystem::path& path,
                                                       std::span <const std::uint8_t> bytes);

    /// @brief Write @p text as the file at @p path, replacing it, and make the folders on the
    ///        way. False, logged, when it fails.
    [[nodiscard]] NEUTRINO_EXPORT bool write_user_text(const std::filesystem::path& path, std::string_view text);

    /// @brief Is there a file or a folder at @p path?
    [[nodiscard]] NEUTRINO_EXPORT bool user_file_exists(const std::filesystem::path& path);

    /// @brief The names of the files and folders in @p directory, the storage's top by default,
    ///        in no particular order. Empty when the folder is missing, or (logged) when it
    ///        cannot be read.
    [[nodiscard]] NEUTRINO_EXPORT std::vector <std::filesystem::path>
    list_user_files(const std::filesystem::path& directory = {});

    /// @brief Remove the file, or the empty folder, at @p path; nothing there is done already.
    ///        False, logged, when it fails.
    [[nodiscard]] NEUTRINO_EXPORT bool remove_user_file(const std::filesystem::path& path);

    /// @brief Rename (move) the file or folder at @p from to @p to, making the folders on the
    ///        way to it. False, logged, when there is nothing at @p from or it fails.
    [[nodiscard]] NEUTRINO_EXPORT bool rename_user_file(const std::filesystem::path& from,
                                                        const std::filesystem::path& to);

    /// @brief Commit what was written: close the storage, which makes the platform keep the
    ///        writes, and open it again. user_storage_ready() may be false for a while after,
    ///        where opening takes time. False, logged, when closing or opening fails; the
    ///        storage stays closed when opening fails.
    [[nodiscard]] NEUTRINO_EXPORT bool commit_user_storage();
}
