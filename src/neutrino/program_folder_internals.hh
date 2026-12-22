//
// Created by igor on 22/12/2026.
//

#pragma once

#include <filesystem>

namespace neutrino::detail {
    /// @p folder without the separator at its end ("/opt/game/" is "/opt/game"), so its last name
    /// is the folder's; a root ("/", "C:\") keeps it, as it is all the root has. Used by
    /// program_folder(), which SDL gives with one.
    [[nodiscard]] std::filesystem::path without_trailing_separator(std::filesystem::path folder);
}
