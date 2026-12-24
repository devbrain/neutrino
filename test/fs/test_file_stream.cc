//
// file_stream (fs.md §3.6, §4.7): an std::istream over a file's bytes, in memory (from_bytes) or
// on disk (from_file). The cases that hold for every stream run twice, as the subcases "memory"
// and "disk"; the disk files live in a fresh temporary folder, removed afterwards.
//

#include <doctest/doctest.h>

#include <neutrino/fs/file_stream.hh>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <istream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <sdlpp/io/iostream.hh>
#include "temporary_folder.hh"

namespace {
    using neutrino::file_stream;
    using neutrino::test::temporary_folder;
    using bytes_ptr = std::shared_ptr <const std::vector <std::uint8_t>>;

    constexpr auto eof = std::char_traits <char>::eof();

    bytes_ptr bytes_of(std::string_view text) {
        return std::make_shared <const std::vector <std::uint8_t>>(text.begin(), text.end());
    }

    std::string text_of(const std::vector <std::uint8_t>& bytes) {
        return {bytes.begin(), bytes.end()};
    }

    /// @p text as a memory stream, then, the test case run again, as a disk stream in @p folder.
    file_stream each_stream(const temporary_folder& folder, std::string_view text) {
        std::optional <file_stream> stream;
        SUBCASE("memory") {
            stream.emplace(file_stream::from_bytes(bytes_of(text)));
        }
        SUBCASE("disk") {
            stream.emplace(file_stream::from_file(folder.write("FILE.DAT", text)));
        }
        REQUIRE(stream.has_value());
        return std::move(*stream);
    }

    // A parser as games write them: it takes any std::istream
    std::string first_word(std::istream& in) {
        std::string word;
        in >> word;
        return word;
    }
}

TEST_SUITE("neutrino::fs file_stream") {
    TEST_CASE("reading, counting and telling are std::istream's") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");
        CHECK(stream.size() == 6);

        char buffer[3] = {};
        stream.read(buffer, 1);
        CHECK(stream.tellg() == 1);
        stream.read(buffer, 2);
        CHECK(std::string(buffer, 2) == "bc");   // telling kept what was read ahead
        CHECK(stream.gcount() == 2);
        CHECK(stream.tellg() == 3);
        CHECK(stream.size() == 6);

        stream.read(buffer, 3);
        CHECK(std::string(buffer, 3) == "def");
        stream.read(buffer, 1);
        CHECK(stream.gcount() == 0);
        CHECK(stream.eof());
        CHECK(stream.fail());
    }

    TEST_CASE("seeking reaches the end, never past it (F28)") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");

        stream.seekg(6);
        CHECK(stream.good());
        CHECK(stream.tellg() == 6);
        stream.seekg(-2, std::ios_base::end);
        CHECK(stream.get() == 'e');
        stream.seekg(-1, std::ios_base::cur);
        CHECK(stream.get() == 'e');

        stream.seekg(7);
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.tellg() == 5);   // a failed seek leaves the position

        stream.seekg(2, std::ios_base::cur);
        CHECK(stream.fail());
        stream.clear();
        stream.seekg(1, std::ios_base::end);
        CHECK(stream.fail());
        stream.clear();
        stream.seekg(-7, std::ios_base::end);
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.get() == 'f');
    }

    TEST_CASE("an offset at the type's limits fails") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");
        stream.get();

        stream.seekg(std::numeric_limits <std::streamoff>::max(), std::ios_base::cur);
        CHECK(stream.fail());
        stream.clear();
        stream.seekg(std::numeric_limits <std::streamoff>::min(), std::ios_base::cur);
        CHECK(stream.fail());
        stream.clear();
        stream.seekg(std::numeric_limits <std::streamoff>::max(), std::ios_base::end);
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.tellg() == 1);
    }

    TEST_CASE("read_all gives the rest and leaves the position at the end") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");
        stream.seekg(2);
        CHECK(text_of(stream.read_all()) == "cdef");
        CHECK(stream.tellg() == 6);

        CHECK(stream.read_all().empty());
        CHECK(stream.good());
        CHECK(stream.get() == eof);

        stream.clear();
        stream.seekg(0);
        CHECK(text_of(stream.read_all()) == "abcdef");
    }

    TEST_CASE("read_all on a failed stream gives nothing and leaves it failed") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");
        stream.seekg(10);
        REQUIRE(stream.fail());
        CHECK(stream.read_all().empty());
        CHECK(stream.fail());
    }

    TEST_CASE("an empty file reads nothing") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "");
        CHECK(stream.size() == 0);
        CHECK(stream.read_all().empty());
        stream.seekg(0);
        CHECK(stream.good());
        stream.seekg(1);
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.get() == eof);
    }

    TEST_CASE("a move hands the buffer, the position and the size over") {
        const temporary_folder folder;
        auto from = each_stream(folder, "abcdef");
        from.get();
        from.get();

        file_stream to(std::move(from));
        CHECK(to.size() == 6);
        CHECK(to.tellg() == 2);
        CHECK(to.get() == 'c');
    }

    TEST_CASE("a stream moved from reads nothing, before and after the stream it moved to") {
        const temporary_folder folder;
        auto from = each_stream(folder, "abcdef");
        {
            file_stream to(std::move(from));
            CHECK(from.rdbuf() == nullptr);
            CHECK(from.bad());
            CHECK(from.size() == 0);
            CHECK(from.get() == eof);
            CHECK(from.read_all().empty());
            CHECK(to.get() == 'a');   // the read through `from` did not move `to`
        }
        from.clear();
        CHECK(from.bad());
        CHECK(from.get() == eof);
        from.seekg(0);
        CHECK(from.fail());
    }

    TEST_CASE("a parser taking std::istream reads it") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "HELLO world");
        CHECK(first_word(stream) == "HELLO");
        CHECK(first_word(stream) == "world");
    }

    TEST_CASE("SDL reads it through sdlpp::from_istream, at the stream's one position") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abcdef");
        auto io = sdlpp::from_istream(stream);
        REQUIRE(io.has_value());

        const auto size = io->size();
        REQUIRE(size.has_value());
        CHECK(*size == 6);

        const auto head = io->read(3);
        REQUIRE(head.has_value());
        CHECK(text_of(*head) == "abc");
        CHECK(stream.tellg() == 3);

        stream.seekg(1);
        const auto tell = io->tell();
        REQUIRE(tell.has_value());
        CHECK(*tell == 1);

        const auto past = io->seek(7, sdlpp::io_seek_pos::set);
        CHECK_FALSE(past.has_value());
    }

    TEST_CASE("a byte is put back only over the same byte") {
        const temporary_folder folder;
        auto stream = each_stream(folder, "abc");

        // Right after a seek: on disk the byte before lies outside what the buffer has read in
        stream.seekg(1);
        stream.putback('z');
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.tellg() == 1);   // a refused putback leaves the position
        CHECK(stream.get() == 'b');

        // The byte just read
        stream.putback('z');
        CHECK(stream.fail());
        stream.clear();
        stream.putback('b');
        CHECK(stream.good());
        CHECK(stream.get() == 'b');

        stream.seekg(1);
        stream.putback('a');
        CHECK(stream.good());
        CHECK(stream.tellg() == 0);
        CHECK(stream.get() == 'a');

        stream.seekg(2);
        stream.unget();
        CHECK(stream.good());
        CHECK(stream.get() == 'b');

        // Nothing comes before the first byte
        stream.seekg(0);
        stream.unget();
        CHECK(stream.fail());
        stream.clear();
        stream.putback('a');
        CHECK(stream.fail());
        stream.clear();
        CHECK(stream.get() == 'a');
    }

    // Memory streams

    TEST_CASE("from_bytes without bytes is an empty file") {
        auto stream = file_stream::from_bytes(nullptr);
        CHECK(stream.size() == 0);
        CHECK(stream.read_all().empty());
        stream.seekg(0);
        CHECK(stream.good());
        CHECK(stream.get() == eof);
    }

    TEST_CASE("the bytes are shared, not copied, and outlive the caller's pointer") {
        auto bytes = bytes_of("abc");
        auto stream = file_stream::from_bytes(bytes);
        CHECK(bytes.use_count() == 2);

        bytes.reset();
        CHECK(stream.get() == 'a');
        CHECK(text_of(stream.read_all()) == "bc");
    }

    TEST_CASE("putting back a different byte leaves the bytes in memory as they are") {
        const auto bytes = bytes_of("abc");
        auto stream = file_stream::from_bytes(bytes);
        stream.seekg(1);
        stream.putback('z');
        CHECK(stream.fail());
        CHECK(text_of(*bytes) == "abc");
    }

    TEST_CASE("moving a stream moved from gives another that reads nothing") {
        auto first = file_stream::from_bytes(bytes_of("abc"));
        file_stream second(std::move(first));
        file_stream third(std::move(first));
        CHECK(third.rdbuf() == nullptr);
        CHECK(third.bad());
        CHECK(third.get() == eof);
        CHECK(second.get() == 'a');

        auto fourth = file_stream::from_bytes(bytes_of("xyz"));
        fourth = std::move(first);
        CHECK(fourth.rdbuf() == nullptr);
        CHECK(fourth.bad());
        CHECK(fourth.size() == 0);
        CHECK(fourth.get() == eof);
    }

    TEST_CASE("move assignment takes the other's bytes and lets its own go") {
        const auto own = bytes_of("xyz");
        auto target = file_stream::from_bytes(own);
        REQUIRE(own.use_count() == 2);

        auto source = file_stream::from_bytes(bytes_of("abcdef"));
        source.get();
        target = std::move(source);
        CHECK(own.use_count() == 1);
        CHECK(target.size() == 6);
        CHECK(target.get() == 'b');

        CHECK(source.rdbuf() == nullptr);
        CHECK(source.bad());
        CHECK(source.get() == eof);
        CHECK(target.get() == 'c');
    }

    TEST_CASE("an exceptions() mask asking for badbit does not throw out of a move") {
        auto from = file_stream::from_bytes(bytes_of("abc"));
        from.exceptions(std::ios_base::badbit | std::ios_base::failbit);
        file_stream to(std::move(from));
        CHECK(to.exceptions() == (std::ios_base::badbit | std::ios_base::failbit));
        CHECK(to.get() == 'a');
        CHECK(from.bad());

        auto target = file_stream::from_bytes(bytes_of("xyz"));
        target.exceptions(std::ios_base::badbit);
        target = std::move(to);
        CHECK(target.get() == 'b');
        CHECK(to.bad());
    }

    // Disk streams

    TEST_CASE("from_file opens the name as written, not only ASCII") {
        const temporary_folder folder;
        const auto path = folder.write("\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB_\xCE\xBB.DAT", "abc");   // файл_λ.DAT
        CHECK(text_of(file_stream::from_file(path).read_all()) == "abc");
    }

    TEST_CASE("from_file throws for a missing file and for a folder, naming the path") {
        const temporary_folder folder;
        CHECK_THROWS_WITH_AS(static_cast <void>(file_stream::from_file(folder.path() / "MISSING.DAT")),
                             doctest::Contains("MISSING.DAT: no such file"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(file_stream::from_file(folder.path() / "NOWHERE" / "FILE.DAT")),
                             doctest::Contains("FILE.DAT: no such file"), std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(file_stream::from_file(folder.path())),
                             doctest::Contains("not a file"), std::runtime_error);
    }

    TEST_CASE("a disk stream's size is the file's when it was opened") {
        const temporary_folder folder;
        const auto path = folder.write("GROWS.DAT", "abcdef");
        auto stream = file_stream::from_file(path);
        {
            std::ofstream more(path, std::ios_base::binary | std::ios_base::app);
            more << "ghi";
        }
        CHECK(stream.size() == 6);
        stream.seekg(9);
        CHECK(stream.fail());
        stream.clear();
        stream.seekg(0);
        CHECK(text_of(stream.read_all()) == "abcdef");
    }

    TEST_CASE("putting back a different byte never writes the file") {
        const temporary_folder folder;
        const auto path = folder.write("FILE.DAT", "abc");
        {
            auto stream = file_stream::from_file(path);
            stream.seekg(1);
            stream.putback('z');
        }
        CHECK(text_of(file_stream::from_file(path).read_all()) == "abc");
    }
}
