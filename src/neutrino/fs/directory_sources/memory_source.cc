#include "memory_source.hh"

#include <utility>

#include <failsafe/exception.hh>

namespace neutrino::detail {
    namespace {
        [[noreturn]] void not_listed(const std::string& location, const std::string& name) {
            THROW_RUNTIME("Cannot find", location + "/" + name + ":", "the folder's listing has no such name");
        }
    }

    memory_source::memory_source(std::shared_ptr <const memory_tree> tree)
        : m_tree(tree ? std::move(tree) : std::make_shared <const memory_tree>()) {
    }

    std::vector <source_entry> memory_source::list() const {
        std::vector <source_entry> entries;
        entries.reserve(m_tree->files.size() + m_tree->subfolders.size());
        for (const auto& [name, bytes] : m_tree->files) {
            entries.push_back({name, entry_kind::file, bytes ? bytes->size() : 0});
        }
        for (const auto& [name, subfolder] : m_tree->subfolders) {
            entries.push_back({name, entry_kind::directory, 0});
        }
        return entries;
    }

    std::shared_ptr <const directory_source> memory_source::subdirectory(const std::string& name) const {
        const auto found = m_tree->subfolders.find(name);
        if (found == m_tree->subfolders.end()) {
            not_listed(location(), name);
        }
        return std::make_shared <memory_source>(found->second);
    }

    file_stream memory_source::open(const std::string& name) const {
        const auto found = m_tree->files.find(name);
        if (found == m_tree->files.end()) {
            not_listed(location(), name);
        }
        return file_stream::from_bytes(found->second);
    }

    std::string memory_source::location() const {
        return "memory";
    }
}
