//
// KE's data folder (fs.md §5.13): `ke <data folder>` finds ke.rsc there whatever its case; a folder
// that is missing, or one without ke.rsc, ends startup in order, the message naming the folder,
// and ke.rsc when that is what is missing (R57).
// The case test copies KE's ke.rsc, so without KE's data folder it is skipped.
//
#include <doctest/doctest.h>

#include <SDL3/SDL.h>

#include <neutrino/fs/directory.hh>

#include <ke/krypton_egg.hh>

#include "ke_session.hh"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <system_error>

namespace {
    /// A fresh folder under the system's temporary folder, removed with everything in it. Its path
    /// is absolute and cleaned, as the disk source names a folder in its messages.
    class temporary_folder {
        public:
            temporary_folder()
                : m_path(std::filesystem::absolute(std::filesystem::temp_directory_path()
                                                   / ("ke_data_" + unique_suffix())).lexically_normal()) {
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

        private:
            static std::string unique_suffix() {
                static int counter = 0;
                return std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_"
                       + std::to_string(++counter);
            }

            std::filesystem::path m_path;
    };

    /// SDL's log while it lives: a failed startup is logged there.
    class sdl_log_capture {
        public:
            sdl_log_capture() {
                SDL_GetLogOutputFunction(&m_previous, &m_previous_data);
                SDL_SetLogOutputFunction(&sdl_log_capture::keep, this);
            }

            ~sdl_log_capture() {
                SDL_SetLogOutputFunction(m_previous, m_previous_data);
            }

            sdl_log_capture(const sdl_log_capture&) = delete;
            sdl_log_capture& operator=(const sdl_log_capture&) = delete;

            [[nodiscard]] bool holds(const std::string& text) const {
                return m_text.find(text) != std::string::npos;
            }

        private:
            static void keep(void* self, int, SDL_LogPriority, const char* message) {
                static_cast <sdl_log_capture*>(self)->m_text += std::string(message) + "\n";
            }

            SDL_LogOutputFunction m_previous = nullptr;
            void* m_previous_data = nullptr;
            std::string m_text;
    };
}

TEST_CASE("KE finds ke.rsc in its data folder whatever its case") {
    const std::string data = krypton_egg::default_data_folder;
    if (!ke_test::has_data(data)) {
        MESSAGE("no KE data at ", data, ": skipped");
        return;
    }
    const temporary_folder folder;
    const auto bytes = neutrino::directory::open(data).file("ke.rsc").open().read_all();
    std::ofstream out(folder.path() / "KE.RSC", std::ios::binary);
    out.write(reinterpret_cast <const char*>(bytes.data()), static_cast <std::streamsize>(bytes.size()));
    out.close();
    REQUIRE(out.good());
    ke_test::session game;
    REQUIRE(game.init(folder.path().string()) == SDL_APP_CONTINUE);
    CHECK(game.frame() == SDL_APP_CONTINUE);
}

TEST_CASE("a data folder without ke.rsc ends startup, the message naming the folder and the file") {
    const temporary_folder folder;
    std::ofstream(folder.path() / "KE.EXE") << "MZ";
    const sdl_log_capture log;
    {
        ke_test::session game;
        CHECK(game.init(folder.path().string()) == SDL_APP_FAILURE);
    }
    CHECK(log.holds("Initialization failed"));
    CHECK(log.holds("no ke.rsc in " + folder.path().string()));
}

TEST_CASE("a missing data folder ends startup, the message naming it") {
    const temporary_folder folder;
    const std::filesystem::path missing = folder.path() / "missing";
    const sdl_log_capture log;
    {
        ke_test::session game;
        CHECK(game.init(missing.string()) == SDL_APP_FAILURE);
    }
    CHECK(log.holds("Initialization failed"));
    CHECK(log.holds("Cannot list " + missing.string()));
}
