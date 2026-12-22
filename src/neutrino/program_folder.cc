//
// Created by igor on 22/12/2026.
//

#include <neutrino/program_folder.hh>

#include <string>
#include <utility>

#include <failsafe/exception.hh>
#include <sdlpp/core/error.hh>
#include <sdlpp/io/filesystem.hh>

#include "program_folder_internals.hh"

namespace neutrino {
    namespace detail {
        std::filesystem::path without_trailing_separator(std::filesystem::path folder) {
            // A separator at the end leaves an empty last name; parent_path() drops it, and leaves
            // a root, which has no relative part, alone.
            if (!folder.has_filename()) {
                return folder.parent_path();
            }
            return folder;
        }
    }

    std::filesystem::path program_folder() {
        // Some platforms fail without a reason (Linux without /proc): an older error must not
        // stand in for one.
        sdlpp::clear_error();
        auto folder = sdlpp::filesystem::get_base_path();
        if (!folder) {
            const std::string& reason = folder.error();
            THROW_RUNTIME("Cannot find the program's folder: ",
                          reason.empty() ? std::string("the platform gives no reason") : reason);
        }
        return detail::without_trailing_separator(std::move(*folder));
    }
}
