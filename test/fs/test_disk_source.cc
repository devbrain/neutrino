//
// The disk source (fs.md §3.1, §3.2): one folder of the host's file system by exact names, on a
// fresh temporary folder. Its methods are reached through directory_source, as the layer does.
//

#include <doctest/doctest.h>

#include <neutrino/fs/directory_source.hh>
#include <neutrino/fs/file_stream.hh>
#include "fs/directory_sources/disk_source.hh"
#include "utils/encoding.hh"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "temporary_folder.hh"

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

// Names are spelled in escapes, so they mean the same bytes however the compiler reads the source.

namespace {
    using neutrino::directory_source;
    using neutrino::entry_kind;
    using neutrino::source_entry;
    using neutrino::utils::path_to_utf8;
    using neutrino::test::temporary_folder;

    constexpr std::string_view igra_png = "\xD0\x98\xD0\x93\xD0\xA0\xD0\x90.PNG"; // ИГРА.PNG

    std::shared_ptr <const directory_source> source_of(const std::filesystem::path& root) {
        return std::make_shared <neutrino::detail::disk_source>(root);
    }

    /// The entry @p name of @p entries; fails the test case if there is none.
    source_entry entry_named(const std::vector <source_entry>& entries, std::string_view name) {
        const auto found = std::find_if(entries.begin(), entries.end(),
                                        [name](const source_entry& e) { return e.name == name; });
        REQUIRE(found != entries.end());
        return *found;
    }

    bool has_entry(const std::vector <source_entry>& entries, std::string_view name) {
        return std::any_of(entries.begin(), entries.end(), [name](const source_entry& e) { return e.name == name; });
    }

    std::string text_of(neutrino::file_stream stream) {
        const auto bytes = stream.read_all();
        return {bytes.begin(), bytes.end()};
    }
}

TEST_SUITE("neutrino::detail disk_source") {
    TEST_CASE("list() gives each file and folder once, by its exact name, kind and size") {
        const temporary_folder folder;
        static_cast <void>(folder.write("WAR2.PAL", "WAR2PL"));
        static_cast <void>(folder.write("readme.txt", ""));
        std::filesystem::create_directory(folder.path() / "PICS");

        const auto entries = source_of(folder.path())->list();
        REQUIRE(entries.size() == 3);
        const auto palette = entry_named(entries, "WAR2.PAL");
        CHECK(palette.kind == entry_kind::file);
        CHECK(palette.size == 6);
        const auto readme = entry_named(entries, "readme.txt");
        CHECK(readme.kind == entry_kind::file);
        CHECK(readme.size == 0);
        const auto pictures = entry_named(entries, "PICS");
        CHECK(pictures.kind == entry_kind::directory);
        CHECK(pictures.size == 0);
        CHECK_FALSE(has_entry(entries, "war2.pal"));
        CHECK_FALSE(has_entry(entries, "."));
        CHECK_FALSE(has_entry(entries, ".."));
    }

    TEST_CASE("an empty folder lists nothing") {
        const temporary_folder folder;
        CHECK(source_of(folder.path())->list().empty());
    }

    TEST_CASE("open() reads the file by the name list() gave") {
        const temporary_folder folder;
        static_cast <void>(folder.write("WAR2.PAL", "WAR2PL"));
        const auto source = source_of(folder.path());
        static_cast <void>(source->list());
        auto stream = source->open("WAR2.PAL");
        CHECK(stream.size() == 6);
        CHECK(text_of(std::move(stream)) == "WAR2PL");
    }

    TEST_CASE("a non-ASCII name is listed in UTF-8 and opens") {
        const temporary_folder folder;
        static_cast <void>(folder.write(igra_png, "png"));
        const auto source = source_of(folder.path());
        const auto entries = source->list();
        CHECK(entry_named(entries, igra_png).size == 3);
        CHECK(text_of(source->open(std::string(igra_png))) == "png");
    }

    TEST_CASE("subdirectory() is the subfolder, listed by its own list()") {
        const temporary_folder folder;
        std::filesystem::create_directory(folder.path() / "PICS");
        static_cast <void>(folder.write("PICS/TILES.BMP", "BM"));
        const auto source = source_of(folder.path());
        static_cast <void>(source->list());

        const auto pictures = source->subdirectory("PICS");
        const auto entries = pictures->list();
        REQUIRE(entries.size() == 1);
        CHECK(entries.front().name == "TILES.BMP");
        CHECK(text_of(pictures->open("TILES.BMP")) == "BM");
        CHECK(pictures->location() == path_to_utf8((folder.path() / "PICS").lexically_normal()));
    }

    TEST_CASE("location() is the folder's absolute path in UTF-8, cleaned") {
        const temporary_folder folder;
        const std::string root = path_to_utf8(folder.path().lexically_normal());
        CHECK(source_of(folder.path())->location() == root);
        CHECK(source_of(folder.path() / "." / "")->location() == root);
        CHECK(source_of(folder.path() / "PICS" / "..")->location() == root);
        CHECK(source_of(".")->location() == path_to_utf8(std::filesystem::current_path()));

        // Lexically, so the check reads nothing either; empty when the folder is on another drive.
        const auto relative = folder.path().lexically_relative(std::filesystem::current_path());
        if (!relative.empty()) {
            CHECK(source_of(relative)->location() == root);
        }

        const auto catalogue = folder.path() / neutrino::utils::path_from_utf8("\xD0\x9A\xD0\x90\xD0\xA2"); // КАТ
        std::filesystem::create_directory(catalogue);
        const std::string separator(1, static_cast <char>(std::filesystem::path::preferred_separator));
        CHECK(source_of(catalogue)->location() == root + separator + "\xD0\x9A\xD0\x90\xD0\xA2");
    }

    TEST_CASE("nothing is read until list(), which throws when the folder cannot be listed") {
        const temporary_folder folder;
        const auto missing = source_of(folder.path() / "MISSING");
        CHECK_THROWS_WITH_AS(static_cast <void>(missing->list()), doctest::Contains("Cannot list"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(missing->list()), doctest::Contains("MISSING"), std::runtime_error);

        const auto not_a_folder = source_of(folder.write("WAR2.PAL", "WAR2PL"));
        CHECK_THROWS_WITH_AS(static_cast <void>(not_a_folder->list()), doctest::Contains("Cannot list"),
                             std::runtime_error);
    }

    TEST_CASE("opening a folder, a file gone since list(), or a name list() did not give throws") {
        const temporary_folder folder;
        std::filesystem::create_directory(folder.path() / "PICS");
        const auto palette = folder.write("WAR2.PAL", "WAR2PL");
        const auto source = source_of(folder.path());

        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("WAR2.PAL")), doctest::Contains("no such name"),
                             std::runtime_error);
        static_cast <void>(source->list());
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("PICS")), doctest::Contains("not a file"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("war2.pal")), doctest::Contains("no such name"),
                             std::runtime_error);
        std::filesystem::remove(palette);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("WAR2.PAL")), doctest::Contains("no such file"),
                             std::runtime_error);
    }

    TEST_CASE("a second list() sees the folder as it is now") {
        const temporary_folder folder;
        const auto old_file = folder.write("OLD.DAT", "old");
        const auto source = source_of(folder.path());
        CHECK(has_entry(source->list(), "OLD.DAT"));

        static_cast <void>(folder.write("NEW.DAT", "new"));
        std::filesystem::remove(old_file);
        const auto entries = source->list();
        CHECK(has_entry(entries, "NEW.DAT"));
        CHECK_FALSE(has_entry(entries, "OLD.DAT"));
        CHECK(text_of(source->open("NEW.DAT")) == "new");
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("OLD.DAT")), doctest::Contains("no such name"),
                             std::runtime_error);
    }

    TEST_CASE("a Windows name with a lone surrogate is listed in its three-byte form and opens (F30)") {
        if constexpr (std::is_same_v <std::filesystem::path::value_type, wchar_t>) {
            const temporary_folder folder;
            const std::wstring name{L'A', static_cast <wchar_t>(0xD800), L'.', L'D', L'A', L'T'};
            static_cast <void>(temporary_folder::write_at(folder.path() / name, "lone"));
            const auto source = source_of(folder.path());
            const auto entries = source->list();
            CHECK(entry_named(entries, "A\xED\xA0\x80.DAT").size == 4);
            CHECK(text_of(source->open("A\xED\xA0\x80.DAT")) == "lone");
        }
    }

#if !defined(_WIN32)
    TEST_CASE("POSIX: a name that is not UTF-8 is listed by its bytes and opens") {
        const temporary_folder folder;
        static_cast <void>(temporary_folder::write_at(folder.path() / std::string("\x8E.DAT"), "dos"));
        const auto source = source_of(folder.path());
        CHECK(entry_named(source->list(), "\x8E.DAT").size == 3);
        CHECK(text_of(source->open("\x8E.DAT")) == "dos");
    }

    TEST_CASE("POSIX: a name holding a backslash is one name; splitting it is the directory's work") {
        const temporary_folder folder;
        static_cast <void>(temporary_folder::write_at(folder.path() / std::string("DATA\\FILE.DAT"), "x"));
        const auto source = source_of(folder.path());
        const auto entries = source->list();
        REQUIRE(entries.size() == 1);
        CHECK(entries.front().name == "DATA\\FILE.DAT");
        CHECK(text_of(source->open("DATA\\FILE.DAT")) == "x");
    }

    TEST_CASE("POSIX: a pipe or a broken link is listed as a file of size 0, and opening it throws") {
        const temporary_folder folder;
        REQUIRE(::mkfifo((folder.path() / "PIPE").c_str(), 0600) == 0);
        std::filesystem::create_symlink("NOWHERE", folder.path() / "LINK.DAT");
        const auto source = source_of(folder.path());
        const auto entries = source->list();
        REQUIRE(entries.size() == 2);
        for (const auto name : {std::string_view("PIPE"), std::string_view("LINK.DAT")}) {
            const auto entry = entry_named(entries, name);
            CHECK(entry.kind == entry_kind::file);
            CHECK(entry.size == 0);
        }
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("PIPE")), doctest::Contains("not a file"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("LINK.DAT")), doctest::Contains("no such file"),
                             std::runtime_error);
    }

    TEST_CASE("POSIX: symbolic links are followed") {
        const temporary_folder folder;
        std::filesystem::create_directory(folder.path() / "PICS");
        static_cast <void>(folder.write("PICS/TILES.BMP", "BM"));
        static_cast <void>(folder.write("WAR2.PAL", "WAR2PL"));
        std::filesystem::create_directory_symlink(folder.path() / "PICS", folder.path() / "PICTURES");
        std::filesystem::create_symlink(folder.path() / "WAR2.PAL", folder.path() / "PALETTE.PAL");
        const auto source = source_of(folder.path());
        const auto entries = source->list();
        CHECK(entry_named(entries, "PICTURES").kind == entry_kind::directory);
        const auto palette = entry_named(entries, "PALETTE.PAL");
        CHECK(palette.kind == entry_kind::file);
        CHECK(palette.size == 6);
        CHECK(text_of(source->open("PALETTE.PAL")) == "WAR2PL");
        const auto pictures = source->subdirectory("PICTURES");
        CHECK(has_entry(pictures->list(), "TILES.BMP"));
    }
#endif
}
