//
// The player's own files (user_storage.hh): opened from application_config's names at ready(),
// closed at quit. Where SDL puts user storage under $XDG_DATA_HOME (Linux and the BSDs), these
// tests point it at a fresh temporary folder, so they leave nothing in the user's own data
// folder. Elsewhere the place cannot be moved, and the tests that need it are skipped.
//

#include <doctest/doctest.h>

#include <neutrino/user_storage.hh>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <SDL3/SDL.h>
#include <failsafe/logger.hh>
#include <failsafe/logger/backend/capture_backend.hh>

#include "test_application.hh"

namespace {
    using failsafe::logger::backends::scoped_log_capture;

    constexpr bool data_home_movable =
#if defined(__unix__) && !defined(__APPLE__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
        true;
#else
        false;
#endif

    // $XDG_DATA_HOME pointed at a fresh folder for the test's life. SDL keeps its own copy of the
    // environment and drops it at SDL_Quit, reading the process's again at the next start (a
    // restart), so the variable is set in both.
    class data_home {
        public:
            data_home()
                : m_root(std::filesystem::temp_directory_path() /
                         ("neutrino_user_storage_" +
                          std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
                std::filesystem::create_directories(m_root);
                const char* old = std::getenv("XDG_DATA_HOME");
                if (old != nullptr) {
                    m_old = old;
                }
                const std::u8string root = m_root.u8string();
                set(std::string(root.begin(), root.end()).c_str());
            }

            ~data_home() {
                set(m_old ? m_old->c_str() : nullptr);
                std::error_code ec;
                std::filesystem::remove_all(m_root, ec);
            }

            data_home(const data_home&) = delete;
            data_home& operator=(const data_home&) = delete;

            [[nodiscard]] std::filesystem::path folder(std::string_view org, std::string_view app) const {
                return m_root / org / app;
            }

            [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_root; }

        private:
            static void set(const char* value) {
                SDL_Environment* env = SDL_GetEnvironment();
                if (value != nullptr) {
                    SDL_setenv_unsafe("XDG_DATA_HOME", value, 1);
                    SDL_SetEnvironmentVariable(env, "XDG_DATA_HOME", value, true);
                } else {
                    SDL_unsetenv_unsafe("XDG_DATA_HOME");
                    SDL_UnsetEnvironmentVariable(env, "XDG_DATA_HOME");
                }
            }

            std::filesystem::path m_root;
            std::optional <std::string> m_old;
    };

    constexpr std::string_view org = "neutrino_test";
    constexpr std::string_view app = "storage";

    neutrino::application_config named_config() {
        neutrino::application_config cfg;
        cfg.title = "user storage";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = sdlpp::window_flags::hidden;
        cfg.organization = std::string(org);
        cfg.application_name = std::string(app);
        return cfg;
    }

    std::vector <std::filesystem::path> sorted(std::vector <std::filesystem::path> v) {
        std::sort(v.begin(), v.end());
        return v;
    }
}

TEST_SUITE("user storage") {
    TEST_CASE("the calls need a running application") {
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::user_storage_ready()),
                             doctest::Contains("needs a running application"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::read_user_text("a.txt")),
                             doctest::Contains("needs a running application"), std::runtime_error);
    }

    TEST_CASE("the calls need application_config's two names") {
        neutrino::test::test_application h("user storage, no names");
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::user_storage_ready()),
                             doctest::Contains("organization and application_name"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::commit_user_storage()),
                             doctest::Contains("organization and application_name"), std::runtime_error);
    }

    TEST_CASE("the two names are set together") {
        for (const bool only_organization : {true, false}) {
            neutrino::application_config cfg = named_config();
            (only_organization ? cfg.application_name : cfg.organization).clear();
            CHECK_THROWS_WITH_AS(neutrino::test::test_application{cfg},
                                 doctest::Contains("set organization and application_name together"),
                                 std::runtime_error);
        }
    }

    TEST_CASE("the names hold only what every platform takes in a folder name") {
        const auto refused = [](std::string organization, std::string application_name, const char* why) {
            neutrino::application_config cfg = named_config();
            cfg.organization = std::move(organization);
            cfg.application_name = std::move(application_name);
            CHECK_THROWS_WITH_AS(neutrino::test::test_application{cfg}, doctest::Contains(why), std::runtime_error);
        };
        for (const char* bad : {"Sky Duel: Remastered", "a/b", "a\\b", "Bad Guy's", "tab\there", "Caf\xc3\xa9", "v1.2"}) {
            CAPTURE(bad);
            refused(bad, "storage", "application_config::organization names the save folder, so it holds only");
            refused("neutrino_test", bad, "application_config::application_name names the save folder, so it holds only");
        }
        for (const char* bad : {" Sky Duel", "Sky Duel "}) {
            CAPTURE(bad);
            refused("neutrino_test", bad, "may not start or end with a space");
        }
        for (const char* bad : {"CON", "nul", "Aux", "prn", "COM1", "lpt9"}) {
            CAPTURE(bad);
            refused(bad, "storage", "may not be a name Windows reserves; got '");
        }
        // Accepted: names that merely start like a reserved one, digits, '-', '_' and inner spaces
        for (const char* good : {"CONSOLE", "COM0", "COM10", "Example Games-2_x"}) {
            CAPTURE(good);
            neutrino::application_config cfg = named_config();
            cfg.organization = good;
            CHECK_NOTHROW(neutrino::test::harness_application{cfg});
        }
    }

    TEST_CASE("the names open the storage; files round-trip; folders are made on the way"
              * doctest::skip(!data_home_movable)) {
        data_home home;
        neutrino::test::test_application h(named_config());
        const std::filesystem::path folder = home.folder(org, app);
        REQUIRE(neutrino::user_storage_ready());

        SUBCASE("a missing file is nullopt, and nothing is logged") {
            scoped_log_capture logs;
            CHECK_FALSE(neutrino::read_user_file("missing.sav").has_value());
            CHECK_FALSE(neutrino::read_user_text("saves/missing.sav").has_value());
            CHECK_FALSE(neutrino::user_file_exists("missing.sav"));
            CHECK(neutrino::list_user_files("no_folder").empty());
            CHECK(neutrino::remove_user_file("missing.sav"));
            CHECK(neutrino::remove_user_file("no_folder/missing.sav"));
            CHECK(logs.count() == 0);
        }

        SUBCASE("text and bytes") {
            REQUIRE(neutrino::write_user_text("settings.ini", "volume=7\n"));
            CHECK(std::filesystem::is_regular_file(folder / "settings.ini"));
            CHECK(neutrino::read_user_text("settings.ini") == std::string("volume=7\n"));

            const std::vector <std::uint8_t> bytes{0, 1, 2, 255};
            REQUIRE(neutrino::write_user_file("scores.bin", bytes));
            CHECK(neutrino::read_user_file("scores.bin") == bytes);

            REQUIRE(neutrino::write_user_text("settings.ini", "volume=3\n"));
            CHECK(neutrino::read_user_text("settings.ini") == std::string("volume=3\n"));

            REQUIRE(neutrino::write_user_text("empty.txt", ""));
            CHECK(neutrino::read_user_text("empty.txt") == std::string());
        }

        SUBCASE("folders, listing, rename and remove") {
            REQUIRE(neutrino::write_user_text("saves/slot1.sav", "one"));
            CHECK(std::filesystem::is_regular_file(folder / "saves" / "slot1.sav"));
            CHECK(neutrino::user_file_exists("saves"));
            CHECK(neutrino::user_file_exists("saves/slot1.sav"));
            CHECK(neutrino::list_user_files() == std::vector <std::filesystem::path>{"saves"});
            CHECK(neutrino::list_user_files("saves") == std::vector <std::filesystem::path>{"slot1.sav"});

            REQUIRE(neutrino::rename_user_file("saves/slot1.sav", "backup/old/slot1.sav"));
            CHECK(std::filesystem::is_regular_file(folder / "backup" / "old" / "slot1.sav"));
            CHECK_FALSE(neutrino::user_file_exists("saves/slot1.sav"));
            CHECK(sorted(neutrino::list_user_files()) == std::vector <std::filesystem::path>{"backup", "saves"});

            REQUIRE(neutrino::remove_user_file("backup/old/slot1.sav"));
            CHECK_FALSE(neutrino::user_file_exists("backup/old/slot1.sav"));
            REQUIRE(neutrino::remove_user_file("backup/old"));
            CHECK(neutrino::list_user_files("backup").empty());
        }

        SUBCASE("a non-ASCII name") {
            // Cyrillic and Greek together ("папка_λ/сохранение_λ.sav"): no single Windows ANSI
            // code page holds both. Escapes mean the same characters however the compiler reads
            // the source (MSVC reads a file without a BOM in the ANSI code page).
            const std::filesystem::path dir(u8"\u043F\u0430\u043F\u043A\u0430_\u03BB");
            const std::filesystem::path name(u8"\u0441\u043E\u0445\u0440\u0430\u043D\u0435\u043D\u0438\u0435_\u03BB.sav");
            REQUIRE(neutrino::write_user_text(dir / name, "x"));
            CHECK(std::filesystem::is_regular_file(folder / dir / name));
            CHECK(neutrino::list_user_files(dir) ==
                  std::vector <std::filesystem::path>{name});
        }

        SUBCASE("a failure is logged and reported") {
            REQUIRE(neutrino::write_user_text("taken", "a file"));
            scoped_log_capture logs;
            CHECK_FALSE(neutrino::write_user_text("taken/inside.txt", "x"));
            CHECK(logs.count("write_user_file()") == 1);
            REQUIRE(neutrino::write_user_text("full/inside.txt", "x"));
            CHECK_FALSE(neutrino::remove_user_file("full"));       // a folder that is not empty
            CHECK(logs.count("remove_user_file()") == 1);
            CHECK_FALSE(neutrino::write_user_text("full", "x"));   // its folders are there; it is one
            CHECK(logs.count("write_user_file(): cannot write full") == 1);
        }

        SUBCASE("a folder read as a file, or a file listed as a folder, is logged") {
            REQUIRE(neutrino::write_user_text("saves/slot1.sav", "one"));
            scoped_log_capture logs;
            CHECK_FALSE(neutrino::read_user_file("saves").has_value());
            CHECK(logs.count("read_user_file(): cannot read saves : it is a folder") == 1);
            CHECK(neutrino::list_user_files("saves/slot1.sav").empty());
            CHECK(logs.count("list_user_files(): cannot list saves/slot1.sav : it is a file") == 1);
        }

        SUBCASE("renaming what is not there fails, and makes no folders") {
            scoped_log_capture logs;
            CHECK_FALSE(neutrino::rename_user_file("missing.sav", "backup/old/missing.sav"));
            CHECK(logs.count("rename_user_file(): cannot rename missing.sav : there is nothing there") == 1);
            CHECK_FALSE(neutrino::user_file_exists("backup"));
        }

        SUBCASE("commit closes the storage and opens it again") {
            REQUIRE(neutrino::write_user_text("kept.txt", "kept"));
            CHECK(neutrino::commit_user_storage());
            REQUIRE(neutrino::user_storage_ready());
            CHECK(neutrino::read_user_text("kept.txt") == std::string("kept"));
        }

        SUBCASE("after the application quits, the calls fail") {
            REQUIRE(neutrino::write_user_text("last.txt", "last"));
            h.shutdown();
            CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::user_storage_ready()),
                                 doctest::Contains("needs a running application"), std::runtime_error);
            CHECK(std::filesystem::is_regular_file(folder / "last.txt"));
        }

        SUBCASE("a restarted application opens it again") {
            REQUIRE(neutrino::write_user_text("across.txt", "across"));
            h.restart();
            REQUIRE(neutrino::user_storage_ready());
            CHECK(neutrino::read_user_text("across.txt") == std::string("across"));
        }
    }

    TEST_CASE("a path must be relative and may not hold '.' or '..'" * doctest::skip(!data_home_movable)) {
        data_home home;
        neutrino::test::test_application h(named_config());
        REQUIRE(neutrino::user_storage_ready());
        for (const char* bad : {"", "/etc/passwd", "../outside.txt", "saves/../x.txt", "./x.txt", "saves/."}) {
            CAPTURE(bad);
            CHECK_THROWS_AS(static_cast <void>(neutrino::write_user_text(bad, "x")), std::runtime_error);
            CHECK_THROWS_AS(static_cast <void>(neutrino::read_user_file(bad)), std::runtime_error);
        }
        CHECK_THROWS_AS(static_cast <void>(neutrino::list_user_files("../")), std::runtime_error);
#if !defined(_WIN32)
        // Part of a name here, which SDL's storage refuses; a separator on Windows
        CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::read_user_file("saves\\slot1.sav")),
                             doctest::Contains("may not hold '\\'"), std::runtime_error);
        CHECK_THROWS_AS(static_cast <void>(neutrino::write_user_text("saves\\slot1.sav", "x")),
                        std::runtime_error);
#endif
        CHECK_NOTHROW(static_cast <void>(neutrino::list_user_files("")));
        CHECK(std::filesystem::is_empty(home.folder(org, app)));
    }

    TEST_CASE("a storage the platform refuses is logged, and never ready" * doctest::skip(!data_home_movable)) {
        data_home home;
        SUBCASE("at the start") {
            // A file where SDL would make the organization's folder
            std::ofstream(home.root() / org) << "in the way";
            neutrino::test::test_application h(named_config());
            CHECK_FALSE(neutrino::user_storage_ready());
            CHECK_THROWS_WITH_AS(static_cast <void>(neutrino::read_user_text("a.txt")),
                                 doctest::Contains("poll user_storage_ready()"), std::runtime_error);
            CHECK_FALSE(neutrino::commit_user_storage());
        }
        SUBCASE("when a commit opens it again") {
            neutrino::test::test_application h(named_config());
            REQUIRE(neutrino::user_storage_ready());
            std::filesystem::remove_all(home.root() / org);
            std::ofstream(home.root() / org) << "in the way";
            // (after the start: ready() installs the engine's log backend)
            scoped_log_capture logs;
            CHECK_FALSE(neutrino::commit_user_storage());
            CHECK(logs.count("user storage: cannot open") == 1);
            CHECK_FALSE(neutrino::user_storage_ready());
        }
    }

    TEST_CASE("the names reach SDL as the application's metadata" * doctest::skip(!data_home_movable)) {
        data_home home;
        neutrino::test::test_application h(named_config());
        CHECK(std::string(SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING)) == app);
        CHECK(std::string(SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING)) == org);
        h.restart();
        CHECK(std::string(SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING)) == app);
    }
}
