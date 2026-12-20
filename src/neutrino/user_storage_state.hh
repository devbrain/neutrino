//
// Created by igor on 20/12/2026.
//

#pragma once

#include <string>

namespace neutrino::detail {
    /// @brief The application's constructor: application_config's two names, which name the save
    ///        folder, are both set or both empty, and hold only what every platform takes in a
    ///        folder name (ENFORCE).
    void check_user_storage_names(const std::string& organization, const std::string& application_name);

    /// @brief The application's ready(): from now on the user_storage.hh calls may be made. With
    ///        both names set, the user storage they name is opened; a refusal is logged.
    void open_user_storage(const std::string& organization, const std::string& application_name);

    /// @brief The application's quit, after teardown(): the storage is closed, which commits it
    ///        (a failure is logged), and the calls may not be made any more.
    void close_user_storage();
}
