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
 * the way. A path reaches the platform as UTF-8, converted from its own encoding. On Windows a
 * path made from a plain std::string reads it in the system's code page, so the engine's UTF-8
 * text becomes a path through UTF-16, with utf8cpp (which comes with failsafe):
 * `std::filesystem::path(utf8::utf8to16(text))`; a literal is a u8 string
 * (`std::filesystem::path(u8"сохранение.sav")`). MSVC reads a source file without a BOM in
 * the system's code page unless given /utf-8, so there a non-ASCII literal needs a BOM in its
 * file or \u escapes. The names list_user_files() gives are paths too:
 * `utf8::utf16to8(p.u16string())` is their UTF-8 text.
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
    NEUTRINO_EXPORT [[nodiscard]] bool user_storage_ready();

    /// @brief The bytes of the file at @p path; nullopt when there is none, or (logged) when it
    ///        cannot be read.
    NEUTRINO_EXPORT [[nodiscard]] std::optional <std::vector <std::uint8_t>>
    read_user_file(const std::filesystem::path& path);

    /// @brief The file at @p path as text, its bytes unchanged (UTF-8 by convention); nullopt
    ///        when there is none, or (logged) when it cannot be read.
    NEUTRINO_EXPORT [[nodiscard]] std::optional <std::string> read_user_text(const std::filesystem::path& path);

    /// @brief Write @p bytes as the file at @p path, replacing it, and make the folders on the
    ///        way. False, logged, when it fails.
    NEUTRINO_EXPORT [[nodiscard]] bool write_user_file(const std::filesystem::path& path,
                                                       std::span <const std::uint8_t> bytes);

    /// @brief Write @p text as the file at @p path, replacing it, and make the folders on the
    ///        way. False, logged, when it fails.
    NEUTRINO_EXPORT [[nodiscard]] bool write_user_text(const std::filesystem::path& path, std::string_view text);

    /// @brief Is there a file or a folder at @p path?
    NEUTRINO_EXPORT [[nodiscard]] bool user_file_exists(const std::filesystem::path& path);

    /// @brief The names of the files and folders in @p directory, the storage's top by default,
    ///        in no particular order. Empty when the folder is missing, or (logged) when it
    ///        cannot be read.
    NEUTRINO_EXPORT [[nodiscard]] std::vector <std::filesystem::path>
    list_user_files(const std::filesystem::path& directory = {});

    /// @brief Remove the file, or the empty folder, at @p path; nothing there is done already.
    ///        False, logged, when it fails.
    NEUTRINO_EXPORT [[nodiscard]] bool remove_user_file(const std::filesystem::path& path);

    /// @brief Rename (move) the file or folder at @p from to @p to, making the folders on the
    ///        way to it. False, logged, when there is nothing at @p from or it fails.
    NEUTRINO_EXPORT [[nodiscard]] bool rename_user_file(const std::filesystem::path& from,
                                                        const std::filesystem::path& to);

    /// @brief Commit what was written: close the storage, which makes the platform keep the
    ///        writes, and open it again. user_storage_ready() may be false for a while after,
    ///        where opening takes time. False, logged, when closing or opening fails; the
    ///        storage stays closed when opening fails.
    NEUTRINO_EXPORT [[nodiscard]] bool commit_user_storage();
}
