#include <neutrino/fs/directory.hh>

#include <utility>

#include <failsafe/exception.hh>
#include "fs/folder.hh"
#include "fs/directory_sources/disk_source.hh"
#include "fs/directory_sources/memory_source.hh"

namespace neutrino {
    namespace {
        /// The request @p path as the messages quote it: an empty one stays visible.
        std::string quoted(std::string_view path) {
            return "\"" + std::string(path) + "\"";
        }

        [[noreturn]] void not_found(std::string_view path, const std::string& location, const std::string& reason) {
            THROW_RUNTIME("Cannot find", quoted(path), "in", location + ":", reason);
        }

        /// The parts of the request @p path, which must name something inside the folder.
        std::vector <std::string> request_parts(std::string_view path, const std::string& location) {
            auto parts = detail::clean_path(path);
            if (!parts || parts->empty()) {
                not_found(path, location, "the path names nothing inside it");
            }
            return std::move(*parts);
        }
    }

    directory::directory(std::shared_ptr <const detail::folder> folder)
        : m_folder(std::move(folder)) {
    }

    directory directory::open(const std::filesystem::path& root) {
        return from(std::make_shared <detail::disk_source>(root));
    }

    directory directory::from(std::shared_ptr <const directory_source> source) {
        return directory(detail::folder::list(std::move(source)));
    }

    directory::builder directory::make() {
        return {};
    }

    std::shared_ptr <const detail::folder>
    directory::walk(std::string_view path, const std::vector <std::string>& parts, std::size_t count) const {
        auto at = m_folder;
        for (std::size_t i = 0; i < count; ++i) {
            auto next = at->find_subfolder(parts[i]);
            if (!next) {
                if (at->kind_of(parts[i]) == entry_kind::file) {
                    not_found(path, location(), parts[i] + " in " + at->location() + " is a file, not a folder");
                }
                not_found(path, location(), "no " + parts[i] + " in " + at->location());
            }
            at = std::move(next);
        }
        return at;
    }

    std::optional <entry_kind> directory::exists(std::string_view path) const {
        const auto parts = detail::clean_path(path);
        if (!parts || parts->empty()) {
            return std::nullopt;
        }
        auto at = m_folder;
        for (std::size_t i = 0; i + 1 < parts->size(); ++i) {
            at = at->find_subfolder((*parts)[i]);
            if (!at) {
                return std::nullopt;
            }
        }
        return at->kind_of(parts->back());
    }

    directory directory::subdirectory(std::string_view path) const {
        const auto parts = request_parts(path, location());
        return directory(walk(path, parts, parts.size()));
    }

    neutrino::file directory::file(std::string_view path) const {
        const auto parts = request_parts(path, location());
        const auto at = walk(path, parts, parts.size() - 1);
        const detail::folder_entry* entry = at->find_file(parts.back());
        if (!entry) {
            if (at->kind_of(parts.back()) == entry_kind::directory) {
                not_found(path, location(), parts.back() + " in " + at->location() + " is a folder, not a file");
            }
            not_found(path, location(), "no " + parts.back() + " in " + at->location());
        }
        return neutrino::file(std::shared_ptr <const detail::folder_entry>(at, entry));
    }

    std::vector <std::string> directory::files() const {
        return m_folder->file_names();
    }

    std::vector <std::string> directory::subdirectories() const {
        return m_folder->subfolder_names();
    }

    std::vector <name_match> directory::match(const name_pattern& pattern) const {
        std::vector <name_match> matches;
        for (const auto& name : m_folder->file_names()) {
            if (auto accepted = pattern.accept(name)) {
                matches.push_back(std::move(*accepted));
            }
        }
        return matches;
    }

    std::string directory::location() const {
        return m_folder->location();
    }

    directory::builder& directory::builder::add_file(std::string name, std::vector <std::uint8_t> bytes) {
        return add_file(std::move(name), std::make_shared <const std::vector <std::uint8_t>>(std::move(bytes)));
    }

    directory::builder&
    directory::builder::add_file(std::string name, std::shared_ptr <const std::vector <std::uint8_t>> bytes) {
        m_files.insert_or_assign(std::move(name), std::move(bytes));
        return *this;
    }

    directory::builder& directory::builder::add_subdirectory(std::string name, const builder& folder) {
        m_subfolders.insert_or_assign(std::move(name),
                                      std::make_shared <const detail::memory_tree>(
                                          detail::memory_tree{folder.m_files, folder.m_subfolders}));
        return *this;
    }

    directory directory::builder::build() {
        auto tree = std::make_shared <const detail::memory_tree>(
            detail::memory_tree{std::move(m_files), std::move(m_subfolders)});
        m_files.clear();
        m_subfolders.clear();
        return from(std::make_shared <detail::memory_source>(std::move(tree)));
    }
}
