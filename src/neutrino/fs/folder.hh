#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <neutrino/fs/directory_source.hh>

namespace neutrino::detail {
    /// The parts of @p path, cleaned: split at '/' and '\', empty parts and "." dropped,
    /// ".." a step back over the part before it, then every final '.' of any other part dropped, and
    /// a part of dots only with them. Nothing when a ".." climbs above the start; no parts when the
    /// path names the start itself.
    [[nodiscard]] std::optional <std::vector <std::string>> clean_path(std::string_view path);

    /// One entry of a folder, from the source that listed it.
    struct folder_entry {
        std::shared_ptr <const directory_source> source; ///< The source that listed it
        std::string source_name; ///< The whole exact name it listed: what open() and subdirectory() take
        std::string name; ///< Its name in this folder: the last part of source_name, cleaned
        std::uint64_t size; ///< Bytes of a file, as listed
    };

    /// One folder's listing, indexed by folded name, and the subfolders entered so far. Its
    /// entries never change once listed; only the cache of subfolders fills. A handle holds it
    /// shared. Not thread-safe.
    class folder {
        public:
            /// The folder @p source gives, listed now. Throws if listing fails.
            [[nodiscard]] static std::shared_ptr <const folder> list(std::shared_ptr <const directory_source> source);

            /// What the cleaned part @p part names here: a file when there are both (warlords' order).
            [[nodiscard]] std::optional <entry_kind> kind_of(const std::string& part) const;

            /// The file the cleaned part @p part names, by the same-name rule (the entry of that exact
            /// name, else the first in byte order); null if none.
            [[nodiscard]] const folder_entry* find_file(const std::string& part) const;

            /// The subfolder the cleaned part @p part names, by the same-name rule, listed the first
            /// time it is entered; null if none. Throws if listing it fails.
            [[nodiscard]] std::shared_ptr <const folder> find_subfolder(const std::string& part) const;

            /// The folded names of the files, sorted, each once.
            [[nodiscard]] std::vector <std::string> file_names() const;

            /// The folded names of the subfolders, sorted, each once.
            [[nodiscard]] std::vector <std::string> subfolder_names() const;

            /// Where the folder is, for messages.
            [[nodiscard]] const std::string& location() const noexcept;

        private:
            /// An entry on its way to its folder: @p parts are its cleaned parts from here down.
            struct pending {
                folder_entry entry;
                entry_kind kind;
                std::vector <std::string> parts;
            };

            /// The subfolders of one folded name: the listed ones, which compete by the same-name rule,
            /// and the entries of the folder the layer makes for that name (from listed names of
            /// several parts), which join each.
            struct subfolders {
                std::vector <folder_entry> listed; ///< Sorted by source_name
                std::vector <pending> inner;
                std::string inner_name; ///< The first in byte order of the inner entries' parts here
                mutable std::vector <std::shared_ptr <const folder>> entered; ///< One per listed, or one
            };

            using files_index = std::map <std::string, std::vector <folder_entry>, std::less <>>;
            using folders_index = std::map <std::string, subfolders, std::less <>>;

            folder(std::string location, std::vector <pending> items);

            /// The folder of @p items, logging one warning for its names that fold alike and the names
            /// @p left_out.
            [[nodiscard]] static std::shared_ptr <const folder>
            make(std::string location, std::vector <pending> items, std::vector <std::string> left_out);

            /// The folder @p source gives, with @p inner, the entries a parent placed in it.
            [[nodiscard]] static std::shared_ptr <const folder>
            listed(const std::shared_ptr <const directory_source>& source, std::vector <pending> inner);

            void warn(std::vector <std::string> left_out) const;

            std::string m_location;
            files_index m_files;
            folders_index m_folders;
    };
}
