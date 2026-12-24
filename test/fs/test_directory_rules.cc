//
// The directory's own rules (fs.md §4.2-§4.5): the same-name rule and its warning, sorted
// listings, paths cleaned in requests and in listed names, the folders the layer makes, listing
// once and caching, and handles outliving their parents. Mostly on memory trees; disk folders where
// only a disk can hold the name.
//

#include <doctest/doctest.h>

#include <neutrino/fs/directory.hh>
#include <neutrino/fs/directory_source.hh>
#include <neutrino/fs/file.hh>
#include <neutrino/fs/file_stream.hh>
#include <neutrino/fs/name_pattern.hh>
#include "fs/directory_sources/memory_source.hh"

#include <failsafe/logger.hh>
#include <failsafe/logger/backend/capture_backend.hh>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "temporary_folder.hh"

// Names that are not ASCII are spelled in escapes, so they mean the same bytes however the compiler
// reads the source.

namespace {
    using failsafe::logger::backends::scoped_log_capture;
    using neutrino::directory;
    using neutrino::directory_source;
    using neutrino::entry_kind;
    using neutrino::source_entry;
    using neutrino::test::temporary_folder;
    using bytes = std::vector <std::uint8_t>;
    using names = std::vector <std::string>;

    bytes bytes_of(std::string_view text) {
        return {text.begin(), text.end()};
    }

    std::string text_of(neutrino::file_stream stream) {
        const auto all = stream.read_all();
        return {all.begin(), all.end()};
    }

    /// The text of the file @p path in @p dir.
    std::string read(const directory& dir, std::string_view path) {
        return text_of(dir.file(path).open());
    }

    /// A folder with one file of each name in @p file_names, each holding its own name.
    directory folder_of(const names& file_names) {
        auto builder = directory::make();
        for (const auto& name : file_names) {
            builder.add_file(name, bytes_of(name));
        }
        return builder.build();
    }

    /// A source in front of a memory tree, counting the listings of it and of every folder below.
    class counting_source final : public directory_source {
        public:
            counting_source(std::shared_ptr <const directory_source> inner, std::shared_ptr <int> lists)
                : m_inner(std::move(inner)),
                  m_lists(std::move(lists)) {
            }

        private:
            [[nodiscard]] std::vector <source_entry> list() const override {
                ++*m_lists;
                return m_inner->list();
            }

            [[nodiscard]] std::shared_ptr <const directory_source>
            subdirectory(const std::string& name) const override {
                return std::make_shared <counting_source>(m_inner->subdirectory(name), m_lists);
            }

            [[nodiscard]] neutrino::file_stream open(const std::string& name) const override {
                return m_inner->open(name);
            }

            [[nodiscard]] std::string location() const override {
                return "counted";
            }

            std::shared_ptr <const directory_source> m_inner;
            std::shared_ptr <int> m_lists;
    };

    /// A source listing the folder SUB that cannot give it: a game source's defect.
    class no_subfolder_source final : public directory_source {
        private:
            [[nodiscard]] std::vector <source_entry> list() const override {
                return {{"SUB", entry_kind::directory, 0}};
            }

            [[nodiscard]] std::shared_ptr <const directory_source> subdirectory(const std::string&) const override {
                return nullptr;
            }

            [[nodiscard]] neutrino::file_stream open(const std::string&) const override {
                return neutrino::file_stream::from_bytes(nullptr);
            }

            [[nodiscard]] std::string location() const override {
                return "broken";
            }
    };

    /// A source listing @p entries in the order given, as a disk may; each file holds its name, and
    /// each subfolder holds one file, its name with ".DAT".
    class ordered_source final : public directory_source {
        public:
            explicit ordered_source(std::vector <source_entry> entries)
                : m_entries(std::move(entries)) {
            }

        private:
            [[nodiscard]] std::vector <source_entry> list() const override {
                return m_entries;
            }

            [[nodiscard]] std::shared_ptr <const directory_source>
            subdirectory(const std::string& name) const override {
                return std::make_shared <ordered_source>(
                    std::vector <source_entry>{{name + ".DAT", entry_kind::file, name.size() + 4}});
            }

            [[nodiscard]] neutrino::file_stream open(const std::string& name) const override {
                return neutrino::file_stream::from_bytes(std::make_shared <const bytes>(bytes_of(name)));
            }

            [[nodiscard]] std::string location() const override {
                return "ordered";
            }

            std::vector <source_entry> m_entries;
    };

    /// root/PICS/TILES.BMP and root/README.TXT.
    directory sample() {
        auto pictures = directory::make();
        pictures.add_file("TILES.BMP", bytes_of("tiles"));
        return directory::make().add_subdirectory("PICS", pictures).add_file("README.TXT", bytes_of("readme")).build();
    }
}

TEST_SUITE("neutrino::directory rules") {
    TEST_CASE("two files folding alike: the exact case wins, else the first in byte order; listed once; warned") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"Readme", "README"});
        CHECK(logs.count("fold alike") == 1);
        CHECK(logs.count("README, Readme") == 1);
        CHECK(read(dir, "README") == "README");
        CHECK(read(dir, "Readme") == "Readme");
        CHECK(read(dir, "readme") == "README");
        CHECK(dir.file("rEADME").name() == "README");
        CHECK(dir.files() == names{"readme"});
        CHECK(logs.count("fold alike") == 1);
    }

    TEST_CASE("the byte order decides when no name has the request's case") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"rEADME", "Readme"});
        CHECK(logs.count("Readme, rEADME") == 1);
        CHECK(read(dir, "README") == "Readme");
        CHECK(read(dir, "readme") == "Readme");
        CHECK(read(dir, "rEADME") == "rEADME");
    }

    TEST_CASE("two subfolders folding alike follow the same rule, each its own folder") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        auto upper = directory::make();
        upper.add_file("UPPER.DAT", bytes_of("U"));
        auto mixed = directory::make();
        mixed.add_file("MIXED.DAT", bytes_of("M"));
        const auto dir = directory::make().add_subdirectory("Data", mixed).add_subdirectory("DATA", upper).build();
        CHECK(logs.count("DATA, Data") == 1);
        CHECK(dir.subdirectory("DATA").files() == names{"upper.dat"});
        CHECK(dir.subdirectory("Data").files() == names{"mixed.dat"});
        CHECK(dir.subdirectory("data").files() == names{"upper.dat"});
        CHECK(read(dir, "Data/mixed.dat") == "M");
        CHECK(dir.subdirectories() == names{"data"});
    }

    TEST_CASE("the byte order is the rule's, whatever order the source lists in") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = directory::from(std::make_shared <ordered_source>(std::vector <source_entry>{
            {"rEADME", entry_kind::file, 6},
            {"Readme", entry_kind::file, 6},
            {"dATA", entry_kind::directory, 0},
            {"Data", entry_kind::directory, 0},
            {"..", entry_kind::file, 0},
            {".", entry_kind::directory, 0},
        }));
        CHECK(logs.count("Readme, rEADME, Data, dATA; names left out, naming nothing inside it: ., ..") == 1);
        CHECK(read(dir, "README") == "Readme");
        CHECK(read(dir, "DATA/data.dat") == "Data.DAT");
        CHECK(read(dir, "dATA/data.dat") == "dATA.DAT");
    }

    TEST_CASE("the byte order is of the exact names, as listed, not cleaned") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"./readme", "README", "x/../Readme"});
        CHECK(logs.count("./readme, README, x/../Readme") == 1);
        CHECK(read(dir, "rEADME") == "./readme");
        CHECK(read(dir, "README") == "README");
        CHECK(read(dir, "Readme") == "x/../Readme");
        CHECK(dir.file("readme").name() == "./readme");
    }

    TEST_CASE("a file and a subfolder of one name never compete and are not warned") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        auto sub = directory::make();
        sub.add_file("INNER.DAT", bytes_of("inner"));
        const auto dir = directory::make().add_file("Maps", bytes_of("file")).add_subdirectory("MAPS", sub).build();
        CHECK(logs.count() == 0);
        CHECK(dir.exists("maps") == entry_kind::file);
        CHECK(read(dir, "MAPS") == "file");
        CHECK(read(dir, "maps/inner.dat") == "inner");
        CHECK(dir.files() == names{"maps"});
        CHECK(dir.subdirectories() == names{"maps"});
    }

    TEST_CASE("listings are the folded names in byte order, each once") {
        // "\xC3\x84" is Ä, folding to "\xC3\xA4" (ä); "\xC3\x9F" is ß, folding to "ss"
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"b.dat", "\xC3\x84.DAT", "A.DAT", "STRA\xC3\x9F" "E", "c.DAT", "C.dat"});
        CHECK(logs.count("C.dat, c.DAT") == 1);
        CHECK(dir.files() == names{"a.dat", "b.dat", "c.dat", "strasse", "\xC3\xA4.dat"});
        CHECK(read(dir, "\xC3\xA4.dat") == "\xC3\x84.DAT");
        CHECK(read(dir, "Strasse") == "STRA\xC3\x9F" "E");
    }

    TEST_CASE("match() looks at this folder's files, folded and sorted, each name ready for file()") {
        auto sub = directory::make();
        sub.add_file("AAM3.PCK", bytes_of("sub"));
        auto builder = directory::make();
        for (const char* name : {"AAM2.PCK", "Aam1.PCK", "AAM1.pck", "aam9.PCK", "AAM4.PCK.", "X/AAM5.PCK"}) {
            builder.add_file(name, bytes_of(name));
        }
        builder.add_subdirectory("AAM6.PCK", directory::make()).add_subdirectory("SUB", sub);
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = builder.build();
        CHECK(logs.count("AAM1.pck, Aam1.PCK") == 1);
        const auto pattern = neutrino::name_pattern::make().prefix_char('a').stem("am").suffix_int_range(1, 8, 1)
                                 .extension("pck").build();
        const auto matches = dir.match(pattern);
        REQUIRE(matches.size() == 3);
        CHECK(matches[0].name == "aam1.pck");
        CHECK(matches[1].name == "aam2.pck");
        CHECK(matches[2].name == "aam4.pck");
        CHECK(read(dir, matches[0].name) == "AAM1.pck");
        CHECK(read(dir, matches[2].name) == "AAM4.PCK.");
    }

    TEST_CASE("a request is cleaned: separators, empty parts, dot parts and a final dot") {
        const auto dir = sample();
        for (const char* path : {"PICS/TILES.BMP", "pics\\tiles.bmp", "/PICS//TILES.BMP", "PICS\\/TILES.BMP\\",
                                 "./PICS/./TILES.BMP", "NONE/../PICS/TILES.BMP", "PICS/TILES.BMP.", "PICS./TILES.BMP",
                                 "PICS/../PICS/TILES.BMP"}) {
            CAPTURE(path);
            CHECK(dir.exists(path) == entry_kind::file);
            CHECK(read(dir, path) == "tiles");
        }
        CHECK(dir.subdirectory("pics/").files() == names{"tiles.bmp"});
        CHECK(dir.subdirectory("/./PICS.").files() == names{"tiles.bmp"});
    }

    TEST_CASE("every final dot is dropped; a part of three dots or more is dropped, as \".\" is") {
        const auto dir = sample();
        for (const char* path : {"PICS../TILES.BMP...", "PICS/.../TILES.BMP", ".../PICS/..../TILES.BMP"}) {
            CAPTURE(path);
            CHECK(read(dir, path) == "tiles");
        }
        CHECK(dir.subdirectory("PICS...").files() == names{"tiles.bmp"});
        for (const char* path : {"...", "....", ".../....", "PICS/.../.."}) {
            CAPTURE(path);
            CHECK_FALSE(dir.exists(path).has_value());
            CHECK_THROWS_WITH_AS(static_cast <void>(dir.file(path)), doctest::Contains("names nothing inside it"),
                                 std::runtime_error);
        }
        CHECK_FALSE(dir.exists("PICS/.../../..").has_value());
    }

    TEST_CASE("every name files(), subdirectories() and match() report is found again by it") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        auto sub = directory::make();
        sub.add_file("IN.DAT", bytes_of("in"));
        const auto dir = directory::make()
                             .add_file("X..", bytes_of("X.."))
                             .add_file("Y...", bytes_of("Y..."))
                             .add_file("Z.DAT.", bytes_of("Z.DAT."))
                             .add_file("...", bytes_of("..."))
                             .add_file("....", bytes_of("...."))
                             .add_subdirectory("DIR..", sub)
                             .build();
        CHECK(logs.count("names left out, naming nothing inside it: ..., ....") == 1);
        CHECK(dir.files() == names{"x", "y", "z.dat"});
        for (const auto& name : dir.files()) {
            CAPTURE(name);
            CHECK(dir.exists(name) == entry_kind::file);
            CHECK(read(dir, name) == dir.file(name).name());
        }
        CHECK(dir.subdirectories() == names{"dir"});
        CHECK(read(dir, dir.subdirectories().front() + "/in.dat") == "in");
        const auto matches = dir.match(neutrino::name_pattern::make().wildcard_stem().build());
        REQUIRE(matches.size() == 3);
        for (const auto& m : matches) {
            CAPTURE(m.name);
            CHECK(dir.exists(m.name) == entry_kind::file);
        }
    }

    TEST_CASE("a path with no parts, or climbing above the folder, names nothing") {
        const auto dir = sample();
        const auto pictures = dir.subdirectory("PICS");
        for (const char* path : {"", "/", ".", "\\\\", "./.", "PICS/..", "../README.TXT", "PICS/../../README.TXT"}) {
            CAPTURE(path);
            CHECK_FALSE(dir.exists(path).has_value());
            CHECK_THROWS_WITH_AS(static_cast <void>(dir.file(path)), doctest::Contains("names nothing inside it"),
                                 std::runtime_error);
            CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory(path)),
                                 doctest::Contains("names nothing inside it"), std::runtime_error);
        }
        CHECK_FALSE(pictures.exists("../README.TXT").has_value());
        CHECK_THROWS_AS(static_cast <void>(pictures.file("../PICS/TILES.BMP")), std::runtime_error);
    }

    TEST_CASE("a file on the way, a missing part, a folder for a file: each throws naming the path and the part") {
        const auto dir = sample();
        CHECK_FALSE(dir.exists("README.TXT/X").has_value());
        CHECK_FALSE(dir.exists("NONE/X").has_value());
        CHECK_THROWS_WITH_AS(
            static_cast <void>(dir.file("readme.txt/x")),
            doctest::Contains("\"readme.txt/x\" in memory: readme.txt in memory is a file, not a folder"),
            std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory("readme.txt")),
                             doctest::Contains("readme.txt in memory is a file, not a folder"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.file("PICS/NONE.BMP")),
                             doctest::Contains("\"PICS/NONE.BMP\" in memory: no NONE.BMP in memory"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory("NONE/PICS")), doctest::Contains("no NONE in memory"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.file("pics")), doctest::Contains("is a folder, not a file"),
                             std::runtime_error);
    }

    TEST_CASE("a listed name of several parts is an entry in a folder the layer makes") {
        auto dir = directory::make()
                       .add_file("DATA/FILE.DAT", bytes_of("file"))
                       .add_file("data\\OTHER.DAT", bytes_of("other"))
                       .add_file("DATA/DEEP/LEAF.DAT", bytes_of("leaf"))
                       .build();
        CHECK(dir.files().empty());
        CHECK(dir.subdirectories() == names{"data"});
        CHECK(dir.exists("data") == entry_kind::directory);
        const auto data = dir.subdirectory("Data");
        CHECK(data.files() == names{"file.dat", "other.dat"});
        CHECK(data.subdirectories() == names{"deep"});
        CHECK(data.location() == "memory/DATA");
        CHECK(read(dir, "data/file.dat") == "file");
        CHECK(read(data, "other.dat") == "other");
        CHECK(read(dir, "DATA/DEEP/LEAF.DAT") == "leaf");
        CHECK(dir.file("data/other.dat").name() == "data\\OTHER.DAT");
    }

    TEST_CASE("a folder the layer makes and a real one of the same folded name are one folder") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        auto deep = directory::make();
        deep.add_file("REAL_LEAF.DAT", bytes_of("real leaf"));
        auto real = directory::make();
        real.add_file("REAL.DAT", bytes_of("real")).add_file("FILE.DAT", bytes_of("real file"));
        real.add_subdirectory("DEEP", deep);
        const auto dir = directory::make()
                             .add_subdirectory("Data", real)
                             .add_file("DATA\\FILE.DAT", bytes_of("listed file"))
                             .add_file("data/NEW.DAT", bytes_of("new"))
                             .add_file("DATA/deep/LEAF.DAT", bytes_of("leaf"))
                             .build();
        CHECK(logs.count() == 0);
        const auto data = dir.subdirectory("DATA");
        CHECK(data.location() == "memory");
        CHECK(data.files() == names{"file.dat", "new.dat", "real.dat"});
        CHECK(logs.count("DATA\\FILE.DAT, FILE.DAT") == 1);
        CHECK(read(data, "FILE.DAT") == "listed file");
        CHECK(read(data, "new.dat") == "new");
        CHECK(read(data, "real.dat") == "real");
        CHECK(dir.subdirectory("data/deep").files() == names{"leaf.dat", "real_leaf.dat"});
        CHECK(read(dir, "data/deep/real_leaf.dat") == "real leaf");
        CHECK(read(dir, "data/deep/leaf.dat") == "leaf");
    }

    TEST_CASE("a listed folder of several parts is entered by its whole exact name") {
        auto sub = directory::make();
        sub.add_file("INNER.DAT", bytes_of("inner"));
        const auto dir = directory::make().add_subdirectory("DATA/SUB", sub).build();
        CHECK(dir.subdirectories() == names{"data"});
        CHECK(dir.subdirectory("data").subdirectories() == names{"sub"});
        CHECK(read(dir, "data/sub/inner.dat") == "inner");
    }

    TEST_CASE("a listed name with a final dot, or a dot part, is cleaned too") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"README.", "./NOTES.TXT", "A/../B.DAT"});
        CHECK(logs.count() == 0);
        CHECK(dir.files() == names{"b.dat", "notes.txt", "readme"});
        CHECK(read(dir, "README") == "README.");
        CHECK(dir.file("readme").name() == "README.");
        CHECK(read(dir, "notes.txt") == "./NOTES.TXT");
        CHECK(read(dir, "b.dat") == "A/../B.DAT");
        CHECK(dir.subdirectories().empty());
    }

    TEST_CASE("a listed name naming nothing inside the folder is left out and warned, once for the folder") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = folder_of({"..", "../OUTSIDE.DAT", ".", "A/..", "KEPT.DAT", "Kept.dat"});
        CHECK(logs.count() == 1);
        CHECK(logs.count("names left out, naming nothing inside it: ., .., ../OUTSIDE.DAT, A/..") == 1);
        CHECK(logs.count("KEPT.DAT, Kept.dat; names left out") == 1);
        CHECK(dir.files() == names{"kept.dat"});
        CHECK(dir.subdirectories().empty());
        CHECK_FALSE(dir.exists("OUTSIDE.DAT").has_value());
    }

    TEST_CASE("a subfolder is warned for when it is first entered, and only then") {
        scoped_log_capture logs(LOGGER_LEVEL_WARN);
        auto sub = directory::make();
        sub.add_file("X.DAT", bytes_of("1")).add_file("x.dat", bytes_of("2"));
        const auto dir = directory::make().add_subdirectory("SUB", sub).build();
        CHECK(logs.count() == 0);
        CHECK(read(dir, "sub/X.DAT") == "1");
        CHECK(logs.count("X.DAT, x.dat") == 1);
        CHECK(read(dir, "SUB/x.dat") == "2");
        CHECK(dir.subdirectory("Sub").files() == names{"x.dat"});
        CHECK(logs.count() == 1);
    }

    TEST_CASE("from() lists at once; a subfolder is listed when first entered, then shared by every handle") {
        auto pictures = std::make_shared <neutrino::detail::memory_tree>();
        pictures->files.emplace("TILES.BMP", std::make_shared <const bytes>(bytes_of("tiles")));
        auto root = std::make_shared <neutrino::detail::memory_tree>();
        root->subfolders.emplace("PICS", pictures);
        const auto lists = std::make_shared <int>(0);
        const auto dir = directory::from(std::make_shared <counting_source>(
            std::make_shared <neutrino::detail::memory_source>(root), lists));
        CHECK(*lists == 1);
        CHECK(dir.location() == "counted");
        CHECK(dir.exists("PICS") == entry_kind::directory);
        CHECK(*lists == 1);
        CHECK(dir.exists("pics/tiles.bmp") == entry_kind::file);
        CHECK(*lists == 2);
        const auto copy = dir;
        CHECK(read(copy, "PICS/TILES.BMP") == "tiles");
        CHECK(copy.subdirectory("Pics").files() == names{"tiles.bmp"});
        CHECK(dir.subdirectory("pics").exists("tiles.bmp") == entry_kind::file);
        CHECK(*lists == 2);
    }

    TEST_CASE("from() refuses a null source; a source giving no subfolder throws when it is entered") {
        CHECK_THROWS_AS(static_cast <void>(directory::from(nullptr)), std::invalid_argument);
        const auto dir = directory::from(std::make_shared <no_subfolder_source>());
        CHECK(dir.exists("sub") == entry_kind::directory);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory("sub")),
                             doctest::Contains("Cannot enter SUB in broken: its source gave no folder"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.exists("sub/x")), doctest::Contains("its source gave no folder"),
                             std::runtime_error);
    }

    TEST_CASE("handles outlive their parents") {
        std::optional <neutrino::file> tiles;
        std::optional <directory> pictures;
        {
            const auto dir = sample();
            tiles = dir.subdirectory("PICS").file("TILES.BMP");
            pictures = dir.subdirectory("pics");
        }
        CHECK(text_of(tiles->open()) == "tiles");
        CHECK(read(*pictures, "tiles.bmp") == "tiles");
        const auto copy = *tiles;
        tiles.reset();
        CHECK(copy.name() == "TILES.BMP");
        CHECK(copy.size() == 5);
        CHECK(text_of(copy.open()) == "tiles");
    }

    TEST_CASE("a handle moved from still names what it named (F27)") {
        auto dir = sample();
        const auto moved = std::move(dir);
        CHECK(dir.location() == "memory");
        CHECK(read(dir, "README.TXT") == "readme");
        CHECK(read(moved, "README.TXT") == "readme");
        auto readme = moved.file("readme.txt");
        auto other = moved.file("pics/tiles.bmp");
        other = std::move(readme);
        CHECK(readme.name() == "README.TXT");
        CHECK(text_of(readme.open()) == "readme");
        CHECK(other.name() == "README.TXT");
        auto pictures = moved.subdirectory("pics");
        pictures = std::move(dir);
        CHECK(dir.files() == names{"readme.txt"});
        CHECK(pictures.files() == names{"readme.txt"});
    }

    TEST_CASE("handles are not default-constructible") {
        CHECK_FALSE(std::is_default_constructible_v <directory>);
        CHECK_FALSE(std::is_default_constructible_v <neutrino::file>);
        CHECK_FALSE(std::is_default_constructible_v <directory::builder>);
        CHECK(std::is_copy_constructible_v <directory>);
        CHECK(std::is_copy_constructible_v <neutrino::file>);
    }

    TEST_CASE("a disk listing is never refreshed; a subfolder is listed when first entered") {
        const temporary_folder folder;
        std::filesystem::create_directory(folder.path() / "SUB");
        static_cast <void>(folder.write("FIRST.DAT", "1"));
        const auto dir = directory::open(folder.path());
        static_cast <void>(folder.write("LATER.DAT", "2"));
        static_cast <void>(folder.write("SUB/BEFORE_ENTERING.DAT", "3"));
        CHECK(dir.files() == names{"first.dat"});
        CHECK_FALSE(dir.exists("later.dat").has_value());
        CHECK_THROWS_AS(static_cast <void>(dir.file("later.dat")), std::runtime_error);
        CHECK(dir.subdirectory("sub").files() == names{"before_entering.dat"});
        static_cast <void>(folder.write("SUB/AFTER_ENTERING.DAT", "4"));
        CHECK(dir.subdirectory("SUB").files() == names{"before_entering.dat"});
        CHECK(directory::open(folder.path()).files() == names{"first.dat", "later.dat"});
    }

    TEST_CASE("a file deleted after listing is still found; open() throws, naming it") {
        const temporary_folder folder;
        const auto path = folder.write("GONE.DAT", "x");
        const auto dir = directory::open(folder.path());
        std::filesystem::remove(path);
        const auto gone = dir.file("gone.dat");
        CHECK_THROWS_WITH_AS(static_cast <void>(gone.open()), doctest::Contains("GONE.DAT"), std::runtime_error);
    }

#if !defined(_WIN32)
    TEST_CASE("POSIX: a disk name holding '\\' is a path; its folder merges with the real one") {
        const temporary_folder folder;
        std::filesystem::create_directory(folder.path() / "Data");
        static_cast <void>(folder.write("Data/REAL.DAT", "real"));
        static_cast <void>(folder.write("DATA\\FILE.DAT", "listed"));
        const auto dir = directory::open(folder.path());
        CHECK(dir.files().empty());
        CHECK(dir.subdirectories() == names{"data"});
        CHECK(dir.subdirectory("data").files() == names{"file.dat", "real.dat"});
        CHECK(read(dir, "data/file.dat") == "listed");
        CHECK(dir.file("DATA/FILE.DAT").name() == "DATA\\FILE.DAT");
        CHECK(read(dir, "data\\real.dat") == "real");
    }

    TEST_CASE("POSIX: a disk name that is not UTF-8 folds byte by byte and is found in any case") {
        const temporary_folder folder;
        static_cast <void>(folder.write("\x81" "ABC.DAT", "bytes"));
        static_cast <void>(folder.write("README.", "dot"));
        const auto dir = directory::open(folder.path());
        CHECK(dir.files() == names{"readme", "\x81" "abc.dat"});
        CHECK(read(dir, "\x81" "aBc.DaT") == "bytes");
        CHECK(dir.file("\x81" "abc.dat").name() == "\x81" "ABC.DAT");
        CHECK(read(dir, "readme") == "dot");
    }
#endif
}
