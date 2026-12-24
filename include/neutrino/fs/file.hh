#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <neutrino/fs/file_stream.hh>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    namespace detail {
        struct folder_entry;
    }

    /// A file found in a directory: it existed when it was found; nothing is read until open().
    /// Copyable; keeps its folder's listing and source alive (fs.md §4.2).
    class NEUTRINO_EXPORT file {
        public:
            /// A copy shares the entry. There is no move: a move copies, so the handle moved from
            /// still names its file (F27: handles are never empty).
            file(const file&) = default;
            file& operator=(const file&) = default;

            /// The file's contents, from the start. Throws if the source cannot open it.
            [[nodiscard]] file_stream open() const;

            /// The exact name on the source ("WAR2.PAL"), for messages.
            [[nodiscard]] const std::string& name() const noexcept;

            /// The file's size when its folder was listed.
            [[nodiscard]] std::uint64_t size() const noexcept;

        private:
            friend class directory;

            /// The entry, sharing ownership of the folder that holds it.
            explicit file(std::shared_ptr <const detail::folder_entry> entry);

            std::shared_ptr <const detail::folder_entry> m_entry;
    };
}
