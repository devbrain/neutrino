#include "folder.hh"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

#include <failsafe/exception.hh>
#include <failsafe/logger.hh>
#include "utils/encoding.hh"

namespace neutrino::detail {
    namespace {
        /// The byte order of the same-name rule (§4.3): of the exact names, as listed.
        bool before(const folder_entry& a, const folder_entry& b) {
            return a.source_name < b.source_name;
        }

        /// The same-name rule (§4.3) over @p entries, sorted by before(): the first whose name is
        /// @p part byte for byte, else the first.
        std::size_t chosen(const std::vector <folder_entry>& entries, const std::string& part) {
            const auto exact = std::find_if(entries.begin(), entries.end(), [&part](const folder_entry& e) {
                return e.name == part;
            });
            return exact == entries.end() ? 0 : static_cast <std::size_t>(std::distance(entries.begin(), exact));
        }

        void append_names(std::string& out, const std::vector <folder_entry>& entries) {
            for (const auto& e : entries) {
                if (!out.empty()) {
                    out += ", ";
                }
                out += e.source_name;
            }
        }
    }

    std::optional <std::vector <std::string>> clean_path(std::string_view path) {
        std::vector <std::string> parts;
        std::size_t start = 0;
        while (true) {
            const std::size_t end = path.find_first_of("/\\", start);
            const std::string_view part = path.substr(start, end == std::string_view::npos ? end : end - start);
            if (part == "..") {
                if (parts.empty()) {
                    return std::nullopt;
                }
                parts.pop_back();
            } else if (part != ".") {
                // Every final '.' goes, as on Windows; a part of dots only goes with them, as "." does
                const std::size_t last = part.find_last_not_of('.');
                if (last != std::string_view::npos) {
                    parts.emplace_back(part.substr(0, last + 1));
                }
            }
            if (end == std::string_view::npos) {
                return parts;
            }
            start = end + 1;
        }
    }

    folder::folder(std::string location, std::vector <pending> items)
        : m_location(std::move(location)) {
        for (auto& item : items) {
            if (item.parts.size() == 1) {
                item.entry.name = std::move(item.parts.front());
                const std::string key = utils::utf8_casefold(item.entry.name);
                if (item.kind == entry_kind::file) {
                    m_files[key].push_back(std::move(item.entry));
                } else {
                    m_folders[key].listed.push_back(std::move(item.entry));
                }
                continue;
            }
            subfolders& slot = m_folders[utils::utf8_casefold(item.parts.front())];
            if (slot.inner.empty() || item.parts.front() < slot.inner_name) {
                slot.inner_name = item.parts.front();
            }
            item.parts.erase(item.parts.begin());
            slot.inner.push_back(std::move(item));
        }
        for (auto& [key, entries] : m_files) {
            std::sort(entries.begin(), entries.end(), before);
        }
        for (auto& [key, slot] : m_folders) {
            std::sort(slot.listed.begin(), slot.listed.end(), before);
            slot.entered.resize(slot.listed.empty() ? 1 : slot.listed.size());
        }
    }

    std::shared_ptr <const folder> folder::list(std::shared_ptr <const directory_source> source) {
        if (!source) {
            THROW_INVALID_ARG("A directory needs a source; this one is null");
        }
        return listed(source, {});
    }

    std::shared_ptr <const folder>
    folder::make(std::string location, std::vector <pending> items, std::vector <std::string> left_out) {
        const std::shared_ptr <const folder> made(new folder(std::move(location), std::move(items)));
        made->warn(std::move(left_out));
        return made;
    }

    std::shared_ptr <const folder>
    folder::listed(const std::shared_ptr <const directory_source>& source, std::vector <pending> inner) {
        std::vector <source_entry> entries = source->list();
        std::vector <pending> items;
        items.reserve(entries.size() + inner.size());
        std::vector <std::string> left_out;
        for (auto& e : entries) {
            auto parts = clean_path(e.name);
            if (!parts || parts->empty()) {
                left_out.push_back(std::move(e.name));
                continue;
            }
            items.push_back({{source, std::move(e.name), {}, e.size}, e.kind, std::move(*parts)});
        }
        std::move(inner.begin(), inner.end(), std::back_inserter(items));
        return make(source->location(), std::move(items), std::move(left_out));
    }

    void folder::warn(std::vector <std::string> left_out) const {
        std::string alike;
        for (const auto& [key, entries] : m_files) {
            if (entries.size() > 1) {
                append_names(alike, entries);
            }
        }
        for (const auto& [key, slot] : m_folders) {
            if (slot.listed.size() > 1) {
                append_names(alike, slot.listed);
            }
        }
        std::sort(left_out.begin(), left_out.end());
        std::string out;
        for (const auto& name : left_out) {
            out += out.empty() ? name : ", " + name;
        }
        if (alike.empty() && out.empty()) {
            return;
        }
        std::string details;
        if (!alike.empty()) {
            details = "names that fold alike, a lookup taking its exact case, else the first in byte order: " + alike;
        }
        if (!out.empty()) {
            details += (details.empty() ? "" : "; ") + std::string("names left out, naming nothing inside it: ") + out;
        }
        LOG_WARN("In", m_location + ":", details);
    }

    std::optional <entry_kind> folder::kind_of(const std::string& part) const {
        const std::string key = utils::utf8_casefold(part);
        if (m_files.contains(key)) {
            return entry_kind::file;
        }
        if (m_folders.contains(key)) {
            return entry_kind::directory;
        }
        return std::nullopt;
    }

    const folder_entry* folder::find_file(const std::string& part) const {
        const auto found = m_files.find(utils::utf8_casefold(part));
        if (found == m_files.end()) {
            return nullptr;
        }
        return &found->second[chosen(found->second, part)];
    }

    std::shared_ptr <const folder> folder::find_subfolder(const std::string& part) const {
        const auto found = m_folders.find(utils::utf8_casefold(part));
        if (found == m_folders.end()) {
            return nullptr;
        }
        const subfolders& slot = found->second;
        if (slot.listed.empty()) {
            auto& made = slot.entered.front();
            if (!made) {
                made = make(m_location + "/" + slot.inner_name, slot.inner, {});
            }
            return made;
        }
        const std::size_t index = chosen(slot.listed, part);
        auto& entered = slot.entered[index];
        if (!entered) {
            const folder_entry& real = slot.listed[index];
            auto source = real.source->subdirectory(real.source_name);
            if (!source) {
                THROW_RUNTIME("Cannot enter", real.source_name, "in", m_location + ":", "its source gave no folder");
            }
            entered = listed(source, slot.inner);
        }
        return entered;
    }

    std::vector <std::string> folder::file_names() const {
        std::vector <std::string> names;
        names.reserve(m_files.size());
        for (const auto& [key, entries] : m_files) {
            names.push_back(key);
        }
        return names;
    }

    std::vector <std::string> folder::subfolder_names() const {
        std::vector <std::string> names;
        names.reserve(m_folders.size());
        for (const auto& [key, slot] : m_folders) {
            names.push_back(key);
        }
        return names;
    }

    const std::string& folder::location() const noexcept {
        return m_location;
    }
}
