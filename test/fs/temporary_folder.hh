#pragma once

#include <doctest/doctest.h>

#include "utils/encoding.hh"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <system_error>

namespace neutrino::test {
    /// A fresh folder under the system's temporary folder, removed with everything in it.
    class temporary_folder {
        public:
            temporary_folder()
                : m_path(std::filesystem::temp_directory_path() / ("neutrino_fs_" + unique_suffix())) {
                std::filesystem::create_directories(m_path);
            }

            ~temporary_folder() {
                std::error_code error;
                std::filesystem::remove_all(m_path, error);
            }

            temporary_folder(const temporary_folder&) = delete;
            temporary_folder& operator=(const temporary_folder&) = delete;

            [[nodiscard]] const std::filesystem::path& path() const {
                return m_path;
            }

            /// Writes @p bytes to the file @p utf8_name in the folder; gives its path.
            [[nodiscard]] std::filesystem::path write(std::string_view utf8_name, std::string_view bytes) const {
                return write_at(m_path / utils::path_from_utf8(utf8_name), bytes);
            }

            /// Writes @p bytes to the file @p file; gives its path.
            static std::filesystem::path write_at(const std::filesystem::path& file, std::string_view bytes) {
                std::ofstream out(file, std::ios_base::binary);
                out.write(bytes.data(), static_cast <std::streamsize>(bytes.size()));
                REQUIRE(out.good());
                return file;
            }

        private:
            static std::string unique_suffix() {
                static int counter = 0;
                return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
                       + "_" + std::to_string(++counter);
            }

            std::filesystem::path m_path;
    };
}
