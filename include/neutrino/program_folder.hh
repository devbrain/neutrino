//
// Created by igor on 22/12/2026.
//

#pragma once

#include <filesystem>

#include <neutrino/neutrino_export.h>

/**
 * @file
 * @brief Where the program's own files are: the folder it runs from.
 *
 * A game ships its data beside its program and finds it from there, wherever the player put
 * the program and whatever folder it was started from:
 *
 * @code
 * const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "hero.png");
 * @endcode
 *
 * The folder is, by platform:
 * - Windows, the BSDs, a macOS program outside a bundle: the folder of the executable.
 * - Linux: the folder of the executable's real file, symbolic links followed.
 * - macOS, in a .app bundle: the bundle's resources, `MyGame.app/Contents/Resources`, where a
 *   bundle keeps its data. A string key SDL_FILESYSTEM_BASE_DIR_TYPE in Info.plist changes it:
 *   `bundle` gives `MyGame.app`, `parent` the folder holding the bundle.
 * - iOS: the app bundle, `MyGame.app`, which holds its resources itself.
 * - The web: `/`, the root of the files packed into the page.
 * - Android: `.`, which SDL's own file reading takes as the files packed into the app;
 *   std::filesystem and std::ifstream do not see them.
 *
 * It is a path with no separator at its end (`/opt/game`, not `/opt/game/`), so it compares and
 * splits as the folder's own name; only a root (`/`, `C:\`) ends with one. The player's own files,
 * settings and saves, go elsewhere: user_storage.hh.
 *
 * program_folder() works before the application starts, too. It is the main thread's call, as
 * the rest of the engine's are.
 */

namespace neutrino {
    /// @brief The folder the program runs from, where its data is shipped. Throws
    ///        std::runtime_error when the platform cannot say (on Linux, when /proc is not
    ///        mounted), with the platform's reason when it gives one.
    [[nodiscard]] NEUTRINO_EXPORT std::filesystem::path program_folder();
}
