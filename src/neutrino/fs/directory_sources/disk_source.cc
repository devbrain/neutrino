//
// Created by igor on 24/12/2026.
//

#include "disk_source.hh"

#include <cstdint>
#include <system_error>
#include <utility>

#include <failsafe/exception.hh>

#include "utils/encoding.hh"

namespace neutrino::detail {
    namespace {
        /// @p root made absolute and cleaned, without reading the disk: "games/./w2/" gives
        /// "<current folder>/games/w2".
        std::filesystem::path absolute_folder(const std::filesystem::path& root) {
            std::filesystem::path folder = std::filesystem::absolute(root).lexically_normal();
            if (folder.has_relative_path() && !folder.has_filename()) {
                folder = folder.parent_path(); // the separator lexically_normal() leaves at the end
            }
            return folder;
        }

        /// What @p entry is (fs.md §3.2, as warlords): a folder when is_directory() says so,
        /// following symbolic links, and a file otherwise: a device, a pipe, a broken link, an entry
        /// whose status cannot be read. Only a regular file has a size; any other file has 0.
        source_entry entry_of(const std::filesystem::directory_entry& entry) {
            std::string name = utils::path_to_utf8(entry.path().filename());
            std::error_code error;
            if (entry.is_directory(error)) {
                return {std::move(name), entry_kind::directory, 0};
            }
            std::uint64_t size = 0;
            if (entry.is_regular_file(error)) {
                const auto bytes = entry.file_size(error);
                if (!error) {
                    size = bytes;
                }
            }
            return {std::move(name), entry_kind::file, size};
        }
    }

    disk_source::disk_source(const std::filesystem::path& root)
        : m_root(absolute_folder(root)) {
    }

    std::vector<source_entry> disk_source::list() const {
        std::vector<source_entry> entries;
        std::map<std::string, std::filesystem::path, std::less<>> paths;
        std::error_code error;
        for (std::filesystem::directory_iterator it(m_root, error), end; !error && it != end; it.increment(error)) {
            source_entry entry = entry_of(*it);
            paths.insert_or_assign(entry.name, it->path());
            entries.push_back(std::move(entry));
        }
        if (error) {
            THROW_RUNTIME("Cannot list", location() + ":", error.message());
        }
        m_paths = std::move(paths);
        return entries;
    }

    std::shared_ptr<const directory_source> disk_source::subdirectory(const std::string& name) const {
        return std::make_shared<disk_source>(path_of(name));
    }

    file_stream disk_source::open(const std::string& name) const {
        return file_stream::from_file(path_of(name));
    }

    std::string disk_source::location() const {
        return utils::path_to_utf8(m_root);
    }

    const std::filesystem::path& disk_source::path_of(const std::string& name) const {
        const auto found = m_paths.find(name);
        if (found == m_paths.end()) {
            THROW_RUNTIME("Cannot find", location() + "/" + name + ":", "the folder's listing has no such name");
        }
        return found->second;
    }
}
