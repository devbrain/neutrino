#include <neutrino/fs/file.hh>

#include <utility>

#include "fs/folder.hh"

namespace neutrino {
    file::file(std::shared_ptr <const detail::folder_entry> entry)
        : m_entry(std::move(entry)) {
    }

    file_stream file::open() const {
        return m_entry->source->open(m_entry->source_name);
    }

    const std::string& file::name() const noexcept {
        return m_entry->source_name;
    }

    std::uint64_t file::size() const noexcept {
        return m_entry->size;
    }
}
