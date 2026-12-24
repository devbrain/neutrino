//
// The memory source (fs.md §3.1, §3.3): one folder of a tree in memory by exact names. Its
// methods are reached through directory_source, as the layer does. Then directory::builder, which
// makes the trees, through the handle it builds: warlords' test_memory_directory.cc, unchanged in
// meaning (its match_files case is match()), and the builder's own rules.
//

#include <doctest/doctest.h>

#include <neutrino/fs/directory.hh>
#include <neutrino/fs/directory_source.hh>
#include <neutrino/fs/file_stream.hh>
#include "fs/directory_sources/memory_source.hh"

#include <failsafe/logger.hh>
#include <failsafe/logger/backend/capture_backend.hh>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
    using neutrino::directory;
    using neutrino::directory_source;
    using neutrino::entry_kind;
    using neutrino::source_entry;
    using neutrino::detail::memory_source;
    using neutrino::detail::memory_tree;
    using bytes_ptr = std::shared_ptr <const std::vector <std::uint8_t>>;

    bytes_ptr bytes_of(std::string_view text) {
        return std::make_shared <const std::vector <std::uint8_t>>(text.begin(), text.end());
    }

    std::shared_ptr <const directory_source> source_of(std::shared_ptr <const memory_tree> tree) {
        return std::make_shared <memory_source>(std::move(tree));
    }

    /// The entry @p name of kind @p kind in @p entries; fails the test case if there is none.
    source_entry entry_named(const std::vector <source_entry>& entries, std::string_view name, entry_kind kind) {
        const auto found = std::find_if(entries.begin(), entries.end(), [name, kind](const source_entry& e) {
            return e.name == name && e.kind == kind;
        });
        REQUIRE(found != entries.end());
        return *found;
    }

    std::string text_of(neutrino::file_stream stream) {
        const auto bytes = stream.read_all();
        return {bytes.begin(), bytes.end()};
    }

    /// WAR2.PAL (6 bytes), README (empty), PICS/ holding TILES.BMP.
    std::shared_ptr <const memory_tree> sample_tree() {
        auto pictures = std::make_shared <memory_tree>();
        pictures->files.emplace("TILES.BMP", bytes_of("BM"));
        auto root = std::make_shared <memory_tree>();
        root->files.emplace("WAR2.PAL", bytes_of("WAR2PL"));
        root->files.emplace("README", bytes_of(""));
        root->subfolders.emplace("PICS", std::move(pictures));
        return root;
    }
}

TEST_SUITE("neutrino::detail memory_source") {
    TEST_CASE("list() gives each file with its size and each subfolder with 0") {
        const auto entries = source_of(sample_tree())->list();
        REQUIRE(entries.size() == 3);
        CHECK(entry_named(entries, "WAR2.PAL", entry_kind::file).size == 6);
        CHECK(entry_named(entries, "README", entry_kind::file).size == 0);
        CHECK(entry_named(entries, "PICS", entry_kind::directory).size == 0);
    }

    TEST_CASE("names are exact: case, separators and dots as given; cleaning is the directory's work") {
        auto tree = std::make_shared <memory_tree>();
        for (const char* name : {"A.DAT", "a.dat", "DATA/FILE.DAT", "DATA\\FILE.DAT", "README.", ".."}) {
            tree->files.emplace(name, bytes_of(name));
        }
        const auto source = source_of(tree);
        const auto entries = source->list();
        REQUIRE(entries.size() == 6);
        for (const char* name : {"A.DAT", "a.dat", "DATA/FILE.DAT", "DATA\\FILE.DAT", "README.", ".."}) {
            CHECK(entry_named(entries, name, entry_kind::file).size == std::string_view(name).size());
            CHECK(text_of(source->open(name)) == name);
        }
    }

    TEST_CASE("a file and a subfolder may share a name, and are kept apart") {
        auto tree = std::make_shared <memory_tree>();
        tree->files.emplace("MAPS", bytes_of("file"));
        tree->subfolders.emplace("MAPS", std::make_shared <memory_tree>());
        const auto source = source_of(tree);
        const auto entries = source->list();
        REQUIRE(entries.size() == 2);
        static_cast <void>(entry_named(entries, "MAPS", entry_kind::file));
        static_cast <void>(entry_named(entries, "MAPS", entry_kind::directory));
        CHECK(text_of(source->open("MAPS")) == "file");
        CHECK(source->subdirectory("MAPS")->list().empty());
    }

    TEST_CASE("open() shares the file's bytes: no copy") {
        const auto bytes = bytes_of("WAR2PL");
        auto tree = std::make_shared <memory_tree>();
        tree->files.emplace("WAR2.PAL", bytes);
        const auto source = source_of(tree);
        REQUIRE(bytes.use_count() == 2);
        {
            auto stream = source->open("WAR2.PAL");
            CHECK(bytes.use_count() == 3);
            CHECK(stream.size() == 6);
            CHECK(text_of(std::move(stream)) == "WAR2PL");
        }
        CHECK(bytes.use_count() == 2);
    }

    TEST_CASE("a file without bytes is empty") {
        auto tree = std::make_shared <memory_tree>();
        tree->files.emplace("EMPTY.DAT", nullptr);
        const auto source = source_of(tree);
        CHECK(entry_named(source->list(), "EMPTY.DAT", entry_kind::file).size == 0);
        auto stream = source->open("EMPTY.DAT");
        CHECK(stream.size() == 0);
        CHECK(text_of(std::move(stream)).empty());
    }

    TEST_CASE("subdirectory() is the subfolder; every folder's location() is \"memory\"") {
        const auto source = source_of(sample_tree());
        CHECK(source->location() == "memory");
        const auto pictures = source->subdirectory("PICS");
        CHECK(pictures->location() == "memory");
        const auto entries = pictures->list();
        REQUIRE(entries.size() == 1);
        CHECK(entry_named(entries, "TILES.BMP", entry_kind::file).size == 2);
        CHECK(text_of(pictures->open("TILES.BMP")) == "BM");
    }

    TEST_CASE("one tree in two places shares its bytes") {
        const auto bytes = bytes_of("BM");
        auto shared = std::make_shared <memory_tree>();
        shared->files.emplace("TILES.BMP", bytes);
        auto tree = std::make_shared <memory_tree>();
        tree->subfolders.emplace("PICS", shared);
        tree->subfolders.emplace("PICTURES", shared);
        const auto source = source_of(tree);
        auto first = source->subdirectory("PICS")->open("TILES.BMP");
        auto second = source->subdirectory("PICTURES")->open("TILES.BMP");
        CHECK(bytes.use_count() == 4);
        CHECK(text_of(std::move(first)) == "BM");
        CHECK(text_of(std::move(second)) == "BM");
    }

    TEST_CASE("the source keeps its tree alive") {
        std::shared_ptr <const directory_source> source;
        std::shared_ptr <const directory_source> pictures;
        {
            source = source_of(sample_tree());
            pictures = source->subdirectory("PICS");
        }
        source.reset();
        CHECK(text_of(pictures->open("TILES.BMP")) == "BM");
    }

    TEST_CASE("an empty tree, or none, is an empty folder") {
        CHECK(source_of(std::make_shared <memory_tree>())->list().empty());
        CHECK(source_of(nullptr)->list().empty());
        CHECK(source_of(nullptr)->location() == "memory");
    }

    TEST_CASE("a name list() did not give, or of the other kind, is refused") {
        const auto source = source_of(sample_tree());
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("war2.pal")), doctest::Contains("no such name"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->open("PICS")), doctest::Contains("no such name"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->subdirectory("WAR2.PAL")), doctest::Contains("no such name"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(source->subdirectory("pics")), doctest::Contains("memory/pics"),
                             std::runtime_error);
    }
}

TEST_SUITE("neutrino::directory memory tree") {
    using bytes = std::vector <std::uint8_t>;

    TEST_CASE("an empty tree holds nothing") {
        const auto dir = directory::make().build();
        CHECK_FALSE(dir.exists("anything").has_value());
        CHECK(dir.files().empty());
        CHECK(dir.subdirectories().empty());
        CHECK(dir.location() == "memory");
    }

    TEST_CASE("exists() says file for a file and directory for a subfolder, in any case") {
        auto sub = directory::make();
        const auto dir =
            directory::make().add_file("Hello.TXT", bytes{1, 2, 3}).add_subdirectory("subdir", sub).build();
        CHECK(dir.exists("Hello.TXT") == entry_kind::file);
        CHECK(dir.exists("hello.txt") == entry_kind::file);
        CHECK(dir.exists("HELLO.TXT") == entry_kind::file);
        CHECK(dir.exists("subdir") == entry_kind::directory);
        CHECK(dir.exists("SUBDIR") == entry_kind::directory);
        CHECK_FALSE(dir.exists("missing").has_value());
    }

    TEST_CASE("file() finds a file in any case; open() reads its bytes") {
        const bytes data{10, 20, 30, 40, 50};
        const auto dir = directory::make().add_file("Armies.PCK", data).build();
        for (const char* name : {"Armies.PCK", "armies.pck", "ARMIES.PCK"}) {
            const auto found = dir.file(name);
            CHECK(found.name() == "Armies.PCK");
            CHECK(found.size() == 5);
            CHECK(found.open().read_all() == data);
        }
    }

    TEST_CASE("file() throws for a missing file and for a folder") {
        auto sub = directory::make();
        const auto dir = directory::make().add_subdirectory("subdir", sub).build();
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.file("missing.txt")), doctest::Contains("no missing.txt in memory"),
                             std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.file("subdir")), doctest::Contains("is a folder, not a file"),
                             std::runtime_error);
    }

    TEST_CASE("subdirectory() gives the subfolder; throws for a file and for a missing one") {
        auto sub = directory::make();
        sub.add_file("inner.txt", bytes{99});
        const auto dir = directory::make().add_subdirectory("sub", sub).add_file("test.txt", bytes{1}).build();
        CHECK(dir.subdirectory("SUB").exists("inner.txt") == entry_kind::file);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory("test.txt")),
                             doctest::Contains("is a file, not a folder"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(dir.subdirectory("missing")), doctest::Contains("no missing in memory"),
                             std::runtime_error);
    }

    TEST_CASE("match() finds the files a pattern accepts") {
        const auto dir = directory::make()
                             .add_file("a0.pck", bytes{1})
                             .add_file("a1.pck", bytes{2})
                             .add_file("a2.pck", bytes{3})
                             .add_file("ashadow.pck", bytes{4})
                             .add_file("readme.txt", bytes{5})
                             .build();
        const auto pattern = neutrino::name_pattern::make().prefix("a").suffix_int_range(0, 8, 1).extension("pck")
                                 .build();
        const auto matched = dir.match(pattern);
        REQUIRE(matched.size() == 3);
        CHECK(matched[2].name == "a2.pck");
        CHECK(dir.file(matched[2].name).open().read_all() == bytes{3});
    }

    TEST_CASE("files() and subdirectories() list the folded names of each kind, sorted") {
        const auto dir = directory::make()
                             .add_file("C.txt", bytes{})
                             .add_file("a.txt", bytes{})
                             .add_file("B.TXT", bytes{})
                             .add_subdirectory("Dir2", directory::make())
                             .add_subdirectory("dir1", directory::make())
                             .build();
        CHECK(dir.files() == std::vector <std::string>{"a.txt", "b.txt", "c.txt"});
        CHECK(dir.subdirectories() == std::vector <std::string>{"dir1", "dir2"});
    }

    TEST_CASE("shared bytes: every open() reads them in place, no copy") {
        const auto data = std::make_shared <const bytes>(bytes{10, 20, 30});
        const auto dir = directory::make().add_file("shared.bin", data).build();
        REQUIRE(data.use_count() == 2);
        const auto found = dir.file("shared.bin");
        auto first = found.open();
        auto second = found.open();
        CHECK(data.use_count() == 4);
        CHECK(first.read_all() == *data);
        CHECK(second.read_all() == *data);
    }

    TEST_CASE("a nested tree, by steps and by a path") {
        auto leaf = directory::make();
        leaf.add_file("data.txt", bytes{42});
        auto mid = directory::make();
        mid.add_subdirectory("leaf", leaf);
        const auto root = directory::make().add_subdirectory("mid", mid).build();
        CHECK(root.subdirectory("mid").subdirectory("leaf").file("data.txt").open().get() == 42);
        CHECK(root.file("MID/LEAF/DATA.TXT").open().get() == 42);
        CHECK(root.exists("mid\\leaf") == entry_kind::directory);
    }

    TEST_CASE("the same name again replaces the entry of its kind") {
        auto first = directory::make();
        first.add_file("one.dat", bytes{1});
        auto second = directory::make();
        second.add_file("two.dat", bytes{2});
        const auto dir = directory::make()
                             .add_file("A.DAT", bytes{1})
                             .add_file("A.DAT", bytes{2, 2})
                             .add_subdirectory("SUB", first)
                             .add_subdirectory("SUB", second)
                             .build();
        CHECK(dir.file("A.DAT").open().read_all() == bytes{2, 2});
        CHECK(dir.subdirectory("SUB").files() == std::vector <std::string>{"two.dat"});
    }

    TEST_CASE("names are exact: add_file(\"A\") and add_file(\"a\") are two files") {
        failsafe::logger::backends::scoped_log_capture logs(LOGGER_LEVEL_WARN);
        const auto dir = directory::make().add_file("A", bytes{1}).add_file("a", bytes{2}).build();
        CHECK(logs.count("fold alike") == 1);
        CHECK(dir.file("A").open().read_all() == bytes{1});
        CHECK(dir.file("a").open().read_all() == bytes{2});
        CHECK(dir.files() == std::vector <std::string>{"a"});
    }

    TEST_CASE("a file and a subfolder may share a name") {
        auto sub = directory::make();
        sub.add_file("inner.txt", bytes{3});
        const auto dir = directory::make().add_file("MAPS", bytes{1}).add_subdirectory("MAPS", sub).build();
        CHECK(dir.exists("maps") == entry_kind::file);
        CHECK(dir.file("maps").open().read_all() == bytes{1});
        CHECK(dir.subdirectory("maps").file("inner.txt").open().read_all() == bytes{3});
    }

    TEST_CASE("add_subdirectory() takes what the builder holds now, sharing the bytes; one builder in two places") {
        const auto data = std::make_shared <const bytes>(bytes{7});
        auto pictures = directory::make();
        pictures.add_file("TILES.BMP", data);
        auto root = directory::make();
        root.add_subdirectory("PICS", pictures).add_subdirectory("PICTURES", pictures);
        pictures.add_file("LATER.BMP", bytes{8});
        const auto dir = root.build();
        CHECK(dir.subdirectory("pics").files() == std::vector <std::string>{"tiles.bmp"});
        CHECK(dir.subdirectory("pictures").files() == std::vector <std::string>{"tiles.bmp"});
        CHECK(data.use_count() == 4);
        CHECK(dir.file("pics/tiles.bmp").open().read_all() == bytes{7});
        CHECK(dir.file("pictures/tiles.bmp").open().read_all() == bytes{7});
    }

    TEST_CASE("a builder added to itself holds what it held before") {
        auto root = directory::make();
        root.add_file("A.DAT", bytes{1});
        root.add_subdirectory("SELF", root);
        const auto dir = root.build();
        CHECK(dir.subdirectory("self").files() == std::vector <std::string>{"a.dat"});
        CHECK(dir.subdirectory("self").subdirectories().empty());
    }

    TEST_CASE("build() leaves the builder empty; the tree it gave stays") {
        auto builder = directory::make();
        builder.add_file("A.DAT", bytes{1}).add_subdirectory("SUB", directory::make());
        const auto first = builder.build();
        const auto second = builder.build();
        CHECK(first.files() == std::vector <std::string>{"a.dat"});
        CHECK(first.subdirectories() == std::vector <std::string>{"sub"});
        CHECK(second.files().empty());
        CHECK(second.subdirectories().empty());
    }

    TEST_CASE("null shared bytes are an empty file") {
        const auto dir = directory::make().add_file("EMPTY.DAT", std::shared_ptr <const bytes>()).build();
        const auto found = dir.file("empty.dat");
        CHECK(found.size() == 0);
        CHECK(found.open().read_all().empty());
    }
}
