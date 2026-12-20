//
// Created by igor on 20/12/2026.
//

#include <neutrino/user_storage.hh>

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>
#include <sdlpp/core/error.hh>
#include <sdlpp/io/storage.hh>

#include "user_storage_state.hh"
#include "utils/utf8_path.hh"

namespace neutrino {
    namespace {
        struct user_storage_state {
            bool running = false;           // between the application's ready() and its quit
            std::string organization;
            std::string application_name;
            std::optional <sdlpp::storage> storage;
        };

        user_storage_state& state() {
            static user_storage_state s;
            return s;
        }

        [[nodiscard]] bool configured(const user_storage_state& s) {
            return !s.organization.empty() && !s.application_name.empty();
        }

        // Opens the storage the names give; a refusal is logged and leaves it closed.
        void open(user_storage_state& s) {
            auto opened = sdlpp::storage::open_user(s.organization, s.application_name);
            if (!opened) {
                LOG_ERROR("user storage: cannot open", s.organization, "/", s.application_name, ":", opened.error());
                s.storage.reset();
                return;
            }
            s.storage.emplace(std::move(*opened));
        }

        // Every call: a running application with both names.
        user_storage_state& configured_state(std::string_view call) {
            user_storage_state& s = state();
            ENFORCE(s.running, call, "needs a running application (from ready() until teardown())");
            ENFORCE(configured(s), call, "needs application_config::organization and application_name");
            return s;
        }

        // Reads and writes: the storage open and ready.
        sdlpp::storage& ready_storage(std::string_view call) {
            user_storage_state& s = configured_state(call);
            ENFORCE(s.storage.has_value() && s.storage->is_ready(), call,
                    "needs the user storage ready: poll user_storage_ready() first");
            return *s.storage;
        }

        // The path as SDL's storage takes it: relative, '/' between the parts, UTF-8.
        [[nodiscard]] std::string storage_path(const std::filesystem::path& path, std::string_view call,
                                               bool may_be_top = false) {
            ENFORCE(may_be_top || !path.empty(), call, "the path is empty");
            ENFORCE(!path.has_root_name() && !path.has_root_directory(), call, "the path must be relative:",
                    path);
            for (const std::filesystem::path& part : path) {
                ENFORCE(part != "." && part != "..", call, "the path may not hold '.' or '..':", path);
            }
            const std::u8string generic = path.generic_u8string();
            // On Windows '\' is a separator and generic_u8string() turned it into '/'; elsewhere
            // it is part of a name, which SDL's storage refuses on every platform.
            ENFORCE(generic.find(u8'\\') == std::u8string::npos, call,
                    "a name may not hold '\\'; use '/' between the parts:", path);
            return {generic.begin(), generic.end()};
        }

        // Makes the folders leading to @p path (all but its last part). False, logged, on failure.
        [[nodiscard]] bool make_parents(sdlpp::storage& storage, const std::filesystem::path& path,
                                        std::string_view call) {
            std::filesystem::path folder;
            const std::filesystem::path parent = path.parent_path();
            for (const std::filesystem::path& part : parent) {
                if (part.empty()) {
                    continue;
                }
                folder /= part;
                const std::u8string generic = folder.generic_u8string();
                const std::string name(generic.begin(), generic.end());
                if (storage.is_directory(name)) {
                    continue;
                }
                if (!storage.create_directory(name)) {
                    LOG_ERROR(call, "cannot make the folder", folder, ":", sdlpp::get_error());
                    return false;
                }
            }
            return true;
        }
    }

    bool user_storage_ready() {
        const user_storage_state& s = configured_state("user_storage_ready()");
        return s.storage.has_value() && s.storage->is_ready();
    }

    std::optional <std::vector <std::uint8_t>> read_user_file(const std::filesystem::path& path) {
        sdlpp::storage& storage = ready_storage("read_user_file()");
        const std::string name = storage_path(path, "read_user_file()");
        if (!storage.is_file(name)) {
            // Nothing there is the first run's case, and silent
            if (storage.is_directory(name)) {
                LOG_ERROR("read_user_file(): cannot read", path, ": it is a folder");
            }
            return std::nullopt;
        }
        auto bytes = storage.read_file(name);
        if (!bytes) {
            LOG_ERROR("read_user_file(): cannot read", path, ":", bytes.error());
            return std::nullopt;
        }
        return std::move(*bytes);
    }

    std::optional <std::string> read_user_text(const std::filesystem::path& path) {
        auto bytes = read_user_file(path);
        if (!bytes) {
            return std::nullopt;
        }
        return std::string(bytes->begin(), bytes->end());
    }

    bool write_user_file(const std::filesystem::path& path, std::span <const std::uint8_t> bytes) {
        sdlpp::storage& storage = ready_storage("write_user_file()");
        const std::string name = storage_path(path, "write_user_file()");
        if (!make_parents(storage, path, "write_user_file():")) {
            return false;
        }
        if (!storage.write_file(name, bytes)) {
            LOG_ERROR("write_user_file(): cannot write", path, ":", sdlpp::get_error());
            return false;
        }
        return true;
    }

    bool write_user_text(const std::filesystem::path& path, std::string_view text) {
        return write_user_file(path, std::span <const std::uint8_t>(
                                         reinterpret_cast <const std::uint8_t*>(text.data()), text.size()));
    }

    bool user_file_exists(const std::filesystem::path& path) {
        sdlpp::storage& storage = ready_storage("user_file_exists()");
        return storage.exists(storage_path(path, "user_file_exists()"));
    }

    std::vector <std::filesystem::path> list_user_files(const std::filesystem::path& directory) {
        sdlpp::storage& storage = ready_storage("list_user_files()");
        const std::string name = storage_path(directory, "list_user_files()", true);
        if (!name.empty() && !storage.is_directory(name)) {
            // A missing folder is silent, as a missing file is
            if (storage.is_file(name)) {
                LOG_ERROR("list_user_files(): cannot list", directory, ": it is a file");
            }
            return {};
        }
        auto names = storage.list_directory(name);
        if (!names) {
            LOG_ERROR("list_user_files(): cannot list", directory, ":", names.error());
            return {};
        }
        std::vector <std::filesystem::path> listed;
        listed.reserve(names->size());
        for (const std::string& entry : *names) {
            listed.push_back(utils::path_from_utf8(entry));
        }
        return listed;
    }

    bool remove_user_file(const std::filesystem::path& path) {
        sdlpp::storage& storage = ready_storage("remove_user_file()");
        const std::string name = storage_path(path, "remove_user_file()");
        // Nothing there is done already. (SDL says so too, except on Windows when a folder on the
        // way is missing.)
        if (!storage.exists(name)) {
            return true;
        }
        if (!storage.remove_path(name)) {
            LOG_ERROR("remove_user_file(): cannot remove", path, ":", sdlpp::get_error());
            return false;
        }
        return true;
    }

    bool rename_user_file(const std::filesystem::path& from, const std::filesystem::path& to) {
        sdlpp::storage& storage = ready_storage("rename_user_file()");
        const std::string old_name = storage_path(from, "rename_user_file()");
        const std::string new_name = storage_path(to, "rename_user_file()");
        // Checked first, so a failed rename makes no folders
        if (!storage.exists(old_name)) {
            LOG_ERROR("rename_user_file(): cannot rename", from, ": there is nothing there");
            return false;
        }
        if (!make_parents(storage, to, "rename_user_file():")) {
            return false;
        }
        if (!storage.rename_path(old_name, new_name)) {
            LOG_ERROR("rename_user_file(): cannot rename", from, "to", to, ":", sdlpp::get_error());
            return false;
        }
        return true;
    }

    bool commit_user_storage() {
        user_storage_state& s = configured_state("commit_user_storage()");
        bool committed = true;
        if (s.storage.has_value()) {
            if (auto closed = s.storage->close(); !closed) {
                LOG_ERROR("commit_user_storage(): the platform did not keep the writes:", closed.error());
                committed = false;
            }
            s.storage.reset();
        }
        open(s);
        return committed && s.storage.has_value();
    }

    namespace detail {
        namespace {
            [[nodiscard]] bool ascii_letter_or_digit(char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
            }

            // The device names Windows reserves in any folder, whatever the case
            [[nodiscard]] bool reserved_on_windows(std::string_view name) {
                std::string upper(name);
                std::transform(upper.begin(), upper.end(), upper.begin(),
                               [](char c) { return static_cast <char>(std::toupper(static_cast <unsigned char>(c))); });
                static constexpr std::array <std::string_view, 4> devices{"CON", "PRN", "AUX", "NUL"};
                if (std::find(devices.begin(), devices.end(), upper) != devices.end()) {
                    return true;
                }
                return upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) &&
                       upper[3] >= '1' && upper[3] <= '9';
            }

            // (Each message is one string: ENFORCE puts a space between its arguments.)
            void check_name(std::string_view field, const std::string& name) {
                const std::string got = "; got '" + name + "'";
                const bool characters = std::all_of(name.begin(), name.end(), [](char c) {
                    return ascii_letter_or_digit(c) || c == ' ' || c == '-' || c == '_';
                });
                ENFORCE(characters, field, "names the save folder, so it holds only ASCII letters, digits, spaces,"
                        " '-' and '_'" + got);
                ENFORCE(name.front() != ' ' && name.back() != ' ', field,
                        "names the save folder, so it may not start or end with a space" + got);
                ENFORCE(!reserved_on_windows(name), field,
                        "names the save folder, so it may not be a name Windows reserves" + got);
            }
        }

        void check_user_storage_names(const std::string& organization, const std::string& application_name) {
            ENFORCE(organization.empty() == application_name.empty(),
                    "application_config: set organization and application_name together; got '" + organization +
                    "' and '" + application_name + "'");
            if (organization.empty()) {
                return;
            }
            check_name("application_config::organization", organization);
            check_name("application_config::application_name", application_name);
        }

        void open_user_storage(const std::string& organization, const std::string& application_name) {
            user_storage_state& s = state();
            s = user_storage_state{};
            s.running = true;
            s.organization = organization;
            s.application_name = application_name;
            if (configured(s)) {
                open(s);
            }
        }

        void close_user_storage() {
            user_storage_state& s = state();
            if (s.storage.has_value()) {
                if (auto closed = s.storage->close(); !closed) {
                    LOG_ERROR("user storage: the platform did not keep the writes at quit:", closed.error());
                }
            }
            s = user_storage_state{};
        }
    }
}
