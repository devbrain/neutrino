#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <neutrino/fs/directory_source.hh>
#include <neutrino/fs/file.hh>
#include <neutrino/fs/name_pattern.hh>
#include <neutrino/neutrino_export.h>

namespace neutrino {
    namespace detail {
        class folder;
        struct memory_tree;
    }

    /// A folder of game data, looked up as DOS does: names in any case, paths with '/' or '\'
    /// (fs.md §4). Copyable; the copies share one listing. Keeps its source alive.
    class NEUTRINO_EXPORT directory {
        public:
            /// A copy shares the listing. There is no move: a move copies, so the handle moved from
            /// still names its folder (F27: handles are never empty).
            directory(const directory&) = default;
            directory& operator=(const directory&) = default;

            /// The folder @p root on disk, listed now. Throws if it is missing, not a folder, or
            /// cannot be listed.
            [[nodiscard]] static directory open(const std::filesystem::path& root);

            /// The folder @p source gives, listed now. Throws if listing it fails, and
            /// std::invalid_argument if @p source is null.
            [[nodiscard]] static directory from(std::shared_ptr <const directory_source> source);

            /// A tree in memory, to build (§3.3).
            class builder;
            [[nodiscard]] static builder make();

            /// What @p path names: a file, a folder, or nothing. Never throws for a name that is
            /// missing; throws only when a folder on the way cannot be listed.
            [[nodiscard]] std::optional <entry_kind> exists(std::string_view path) const;

            /// The folder @p path. Throws if a part is missing or is a file, or the path names
            /// nothing inside this folder.
            [[nodiscard]] directory subdirectory(std::string_view path) const;

            /// The file @p path, found but not read. Throws if a part is missing, a part on the way
            /// is a file, the last part is a folder, or the path names nothing inside this folder.
            [[nodiscard]] neutrino::file file(std::string_view path) const;

            /// The folded names of the folder's files, sorted, each once.
            [[nodiscard]] std::vector <std::string> files() const;

            /// The folded names of the folder's subfolders, sorted, each once.
            [[nodiscard]] std::vector <std::string> subdirectories() const;

            /// The folder's files that @p pattern accepts, sorted by folded name.
            [[nodiscard]] std::vector <name_match> match(const name_pattern& pattern) const;

            /// Where the folder is, for messages (the source's location()).
            [[nodiscard]] std::string location() const;

        private:
            explicit directory(std::shared_ptr <const detail::folder> folder);

            /// The folder the first @p count parts of @p parts name, for the request @p path.
            [[nodiscard]] std::shared_ptr <const detail::folder>
            walk(std::string_view path, const std::vector <std::string>& parts, std::size_t count) const;

            std::shared_ptr <const detail::folder> m_folder;
    };

    /// A tree of files in memory, built name by name: an archive unpacked by the game, test data.
    /// Names are exact: folding is the directory's work. Never throws.
    class NEUTRINO_EXPORT directory::builder {
        public:
            /// The file @p name holding @p bytes; the same name again replaces it.
            builder& add_file(std::string name, std::vector <std::uint8_t> bytes);

            /// The file @p name sharing @p bytes: every open() reads them without a copy. Null
            /// bytes are an empty file. The same name again replaces it.
            builder& add_file(std::string name, std::shared_ptr <const std::vector <std::uint8_t>> bytes);

            /// The subfolder @p name, holding what @p folder holds now, its bytes shared; the same
            /// name again replaces it.
            builder& add_subdirectory(std::string name, const builder& folder);

            /// The tree, as a folder handle, listed at once. Leaves the builder empty.
            [[nodiscard]] directory build();

        private:
            friend class directory;
            builder() = default;

            std::map <std::string, std::shared_ptr <const std::vector <std::uint8_t>>, std::less <>> m_files;
            std::map <std::string, std::shared_ptr <const detail::memory_tree>, std::less <>> m_subfolders;
    };
}
