//
// Created by igor on 24/12/2026.
//

#pragma once

#include <vector>
#include <string>
#include <cstdint>
#include <memory>

#include <neutrino/fs/file_stream.hh>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    /// What an entry of a folder is.
    enum class entry_kind { file, directory };

    /// One entry of a source's folder, as the source lists it.
    struct source_entry {
        std::string name; ///< The exact name (UTF-8 when the source has it so; any bytes otherwise)
        entry_kind kind;
        std::uint64_t size; ///< Bytes of a file; 0 for a folder
    };

    /// One folder of game data, by exact names: a disk folder, a memory tree, a game archive,
    /// libvfs. A directory handle lists it once and does every lookup itself (fs.md §2.1).
    class NEUTRINO_EXPORT directory_source {
        public:
            virtual ~directory_source();

            /// The folder's entries, in any order, each name once per kind. Never "." or "..".
            [[nodiscard]] virtual std::vector <source_entry> list() const = 0;

            /// The source of the subfolder @p name, a name list() gave as a directory.
            [[nodiscard]] virtual std::shared_ptr <const directory_source>
            subdirectory(const std::string& name) const = 0;

            /// The file @p name, a name list() gave as a file, opened for reading.
            [[nodiscard]] virtual file_stream open(const std::string& name) const = 0;

            /// Where this folder is, for messages: an OS path, "memory", "W2DS.FGI".
            [[nodiscard]] virtual std::string location() const = 0;
    };
}
