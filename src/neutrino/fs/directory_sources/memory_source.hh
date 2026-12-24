#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <neutrino/fs/directory_source.hh>

namespace neutrino::detail {
    /// A tree of files in memory, by exact names: each file's bytes, shared, and each subfolder, a
    /// tree of its own. A file and a subfolder may share a name. Once a memory_source holds a tree,
    /// nothing changes it.
    struct memory_tree {
        std::map <std::string, std::shared_ptr <const std::vector <std::uint8_t>>, std::less <>> files;
        std::map <std::string, std::shared_ptr <const memory_tree>, std::less <>> subfolders;
    };

    /// A folder of a tree in memory (fs.md §3.3); directory::builder makes the tree. Its
    /// location() is "memory".
    class memory_source final : public directory_source {
        public:
            /// The folder @p tree; a null tree is an empty folder.
            explicit memory_source(std::shared_ptr <const memory_tree> tree);

        private:
            [[nodiscard]] std::vector <source_entry> list() const override;
            [[nodiscard]] std::shared_ptr <const directory_source> subdirectory(const std::string& name) const override;
            [[nodiscard]] file_stream open(const std::string& name) const override;
            [[nodiscard]] std::string location() const override;

            std::shared_ptr <const memory_tree> m_tree;
    };
}
