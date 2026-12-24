//
// Created by igor on 24/12/2026.
//

#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <neutrino/fs/directory_source.hh>

namespace neutrino::detail {
    /// A folder of the host's file system (fs.md §3.2).
    class disk_source final : public directory_source {
        public:
            /// The folder @p root, made absolute. Nothing is read until list().
            explicit disk_source(const std::filesystem::path& root);

        private:
            [[nodiscard]] std::vector<source_entry> list() const override;
            [[nodiscard]] std::shared_ptr<const directory_source> subdirectory(const std::string& name) const override;
            [[nodiscard]] file_stream open(const std::string& name) const override;
            [[nodiscard]] std::string location() const override;

            /// The path list() found @p name at. Throws if list() gave no such name.
            [[nodiscard]] const std::filesystem::path& path_of(const std::string& name) const;

            std::filesystem::path m_root;
            /// Each name the last list() gave, and its path: open() and subdirectory() never turn a
            /// name back into a path, so every name opens, a Windows one with a lone surrogate too.
            mutable std::map<std::string, std::filesystem::path, std::less<>> m_paths;
    };
}
