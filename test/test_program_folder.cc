//
// The folder the program runs from (program_folder.hh): here, the folder of neutrino_tests,
// whose file name CMake gives as NEUTRINO_TESTS_FILE_NAME. The platform's refusal, which throws,
// needs a system without /proc (or the like) and is not provoked here. The separator SDL ends the
// folder with is taken off by a helper, tested on its own for the paths SDL gives elsewhere.
//

#include <doctest/doctest.h>

#include <neutrino/program_folder.hh>

#include <filesystem>

#include "program_folder_internals.hh"

#ifndef NEUTRINO_TESTS_FILE_NAME
#error "NEUTRINO_TESTS_FILE_NAME must name the test program's file"
#endif

TEST_SUITE("program_folder") {
    TEST_CASE("program_folder: the folder holding the running program, with no separator at its end") {
        const std::filesystem::path folder = neutrino::program_folder();
        CHECK(folder.is_absolute());
        CHECK(std::filesystem::is_directory(folder));
        CHECK(std::filesystem::is_regular_file(folder / NEUTRINO_TESTS_FILE_NAME));
        CHECK((folder.has_filename() || !folder.has_relative_path())); // a name at its end, or a root
#if defined(__linux__) && !defined(__ANDROID__)
        // The executable as the kernel knows it, links followed, as SDL reads it
        CHECK(folder == std::filesystem::canonical("/proc/self/exe").parent_path());
#endif
    }

    TEST_CASE("program_folder: a folder loses the separator at its end; a root keeps it") {
        using neutrino::detail::without_trailing_separator;
        using std::filesystem::path;

        CHECK(without_trailing_separator(path("/opt/game/")).native() == path("/opt/game").native());
        CHECK(without_trailing_separator(path("/opt/game")).native() == path("/opt/game").native());
        CHECK(without_trailing_separator(path("/")).native() == path("/").native());
        CHECK(without_trailing_separator(path("./")).native() == path(".").native()); // Android
#if defined(_WIN32)
        CHECK(without_trailing_separator(path("C:\\Games\\W2\\")).native() == path("C:\\Games\\W2").native());
        CHECK(without_trailing_separator(path("C:\\")).native() == path("C:\\").native());
        CHECK(without_trailing_separator(path("\\\\server\\share\\games\\")).native()
              == path("\\\\server\\share\\games").native());
#endif
    }
}
