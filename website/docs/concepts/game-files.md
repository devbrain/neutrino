---
sidebar_position: 8
title: The game's files
description: The data a game ships, found from the program's folder, and the file layer that reads it as DOS did — names in any case, folders on disk, in memory or inside the game's own archives.
---

# The game's files

A game reads two kinds of files. The player's settings and saves live in the place the platform
keeps for them: [the player's files](./player-files.md). This page is about the other kind, the
files the game ships: its pictures and sounds, or the data of an original DOS game. Where they
are is `program_folder()`, in `<neutrino/program_folder.hh>`; the file layer that reads folders of
them is in `<neutrino/fs/...>`. All of it comes with `<neutrino/neutrino.hh>`.

## The program's folder

`program_folder()` is the folder the program runs from, where its data is shipped. A game finds
its files from there, wherever the player put the program and whatever folder it was started
from:

```cpp
const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "hero.png");
```

A relative path, `"assets/hero.png"`, is looked up in the current folder instead, and that is
whatever started the program chose: the terminal's folder, the file manager's, a shortcut's, the
IDE's build folder. The same program finds its files when started one way and not another.
`program_folder()` does not depend on it. A helper, as the tutorials have, keeps the call in one
place:

```cpp
#include <neutrino/program_folder.hh>

// The build copies the game's assets beside the program, into assets/
[[nodiscard]] std::filesystem::path asset_path(const std::string& filename) {
    return neutrino::program_folder() / "assets" / filename;
}
```

The folder is, by platform:

| Platform | `program_folder()` |
|---|---|
| Windows, the BSDs, macOS outside a bundle | The folder of the executable |
| Linux | The folder of the executable's real file, symbolic links followed: a link in `~/bin` still finds the data beside the program |
| macOS, in a `.app` bundle | The bundle's resources, `MyGame.app/Contents/Resources`. A string key `SDL_FILESYSTEM_BASE_DIR_TYPE` in `Info.plist` changes it: `bundle` gives `MyGame.app`, `parent` the folder holding the bundle |
| iOS | The app bundle, `MyGame.app` |
| The web | `/`, the root of the files packed into the page |
| Android | `.`, which SDL's own file reading takes as the files packed into the app; `std::filesystem` and `std::ifstream` do not see them |

The path has no separator at its end (`/opt/game`, not `/opt/game/`), so it compares and splits
as the folder's own name; only a root (`/`, `C:\`) ends with one. The call works before the
application starts too, and is made on the main thread, as the rest of the engine's are. When the
platform cannot say where the program is (Linux without `/proc` mounted), it throws
`std::runtime_error`, with the platform's reason when it gives one.

### Putting the files there

The build puts the data beside the program. The tutorials do it in `tutorials/CMakeLists.txt`:
each asset is a custom command that copies it into `assets/` beside the programs (`bin/assets`,
or `bin/<config>/assets` with a multi-config generator such as Visual Studio, Xcode or Ninja
Multi-Config); a custom target, `neutrino_tutorials_assets`, depends on every copy; and each
program that loads them depends on that target. A changed file is copied again at the next
build, an unchanged one is left alone. A game's own CMake can do the same:

```cmake
add_executable(sky_duel main.cc)
target_link_libraries(sky_duel PRIVATE neutrino::neutrino)

# The program goes into bin/ (bin/<config>/ with a multi-config generator); its data, beside it
set_target_properties(sky_duel PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
get_property(sky_duel_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(sky_duel_multi_config)
    set(sky_duel_assets_dir "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/assets")
else()
    set(sky_duel_assets_dir "${CMAKE_BINARY_DIR}/bin/assets")
endif()

set(SKY_DUEL_ASSETS hero.png boom.wav)
set(sky_duel_asset_copies)
foreach(asset IN LISTS SKY_DUEL_ASSETS)
    add_custom_command(
        OUTPUT "${sky_duel_assets_dir}/${asset}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${sky_duel_assets_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}"
                "${sky_duel_assets_dir}/${asset}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}"
        VERBATIM)
    list(APPEND sky_duel_asset_copies "${sky_duel_assets_dir}/${asset}")
endforeach()
add_custom_target(sky_duel_assets DEPENDS ${sky_duel_asset_copies})
add_dependencies(sky_duel sky_duel_assets)
```

A generator expression in `OUTPUT` needs CMake 3.20 or later. A game that reads an original DOS
game's data, which it cannot ship, takes its folder from the player instead (Krypton Egg takes it
on the command line, `ke <data folder>`) and reads it with the file layer below.

## The file layer

A game that brings back an old DOS game reads that game's data: a folder of files with DOS names.
DOS did not care about case: the files of an installed game reach a Linux or macOS disk in
whatever case the installer or the unpacker chose (`WARLORDS.EXE`, `Warlords.exe`, `ke.rsc`), and
the game's own code asks for them in yet another, with `\` between the folders. Some of the data
is packed into the game's own archives, and some the game unpacks into memory. The file layer
finds a name whatever its case on both sides, and reads every folder — on disk, in memory, inside
an archive — through one interface, so a loader does not care where its file came from.

| Type | Header | What it is |
|---|---|---|
| `directory` | `fs/directory.hh` | A folder: finds names in any case, lists what it holds |
| `file` | `fs/file.hh` | A file found in a folder, not read yet |
| `file_stream` | `fs/file_stream.hh` | An opened file's bytes: an `std::istream` |
| `name_pattern`, `name_match` | `fs/name_pattern.hh` | Families of names: `aam1.pck` ... `aam8.pck` |
| `directory_source` | `fs/directory_source.hh` | What a folder is made of: where a game's own archive format plugs in |

A game's own files, in names and formats it chose, can do without the layer:
`program_folder() / "assets" / ...` and the loaders that take a path are enough for them.

### Opening a folder

```cpp
#include <neutrino/fs/directory.hh>
#include <neutrino/program_folder.hh>

const neutrino::directory data = neutrino::directory::open(neutrino::program_folder() / "data");
neutrino::file_stream rsc = data.file("KE.RSC").open();   // ke.rsc on the disk, or Ke.Rsc
```

`directory::open(root)` lists the folder at once, and throws if it is missing, is not a folder or
cannot be listed. A relative root is taken from the current folder, with the trouble above. A
subfolder is listed the first time a lookup goes into it, and the listing is kept: every later
lookup, and every copy of every handle, shares it. A listing is never read again, so a file made
on the disk after its folder was listed is not seen; opening the root again lists it afresh.
That suits shipped data, which does not change while the game runs.

`directory` and `file` are handles: copyable, cheap, sharing the listings inside. They are never
empty. There is no default constructor, and a move copies, so the handle moved from still names
its folder; a member that is set later, or may be missing, is a `std::optional<neutrino::directory>`.
A `file` keeps its folder's listing alive after every `directory` is gone, and a `file_stream`
keeps its bytes, or its open file, alive after the `file` is gone. The layer is not thread-safe:
one thread at a time uses a tree of handles and the streams from it.

### Finding a file

| Call | Gives |
|---|---|
| `exists(path)` | `entry_kind::file`, `entry_kind::directory`, or `nullopt`; never throws for a missing name |
| `file(path)` | The file, found but not read |
| `subdirectory(path)` | The folder, as a `directory` |
| `files()`, `subdirectories()` | The folder's names, folded, sorted, each once; this folder only, not below it |
| `match(pattern)` | The folder's files a pattern accepts (below) |
| `location()` | Where the folder is, for messages: a disk path, or `memory` |

Finding and reading are two steps. `file()` checks that the file is there; `file::open()` reads it,
each time from the start, as often as it is called. So a game can find every file it will need
at the start, where a missing one stops it at once with a message naming it, and read them later,
one at a time behind a progress bar:

```cpp
class level_loader {
    public:
        explicit level_loader(const neutrino::directory& data)
            : m_terrain(data.subdirectory("terrain0")) {
            // Found at the start: a missing one throws here, naming it
            for (int i = 0; i < 9; ++i) {
                m_armies.push_back(m_terrain.file("a" + std::to_string(i) + ".pck"));
            }
            if (data.exists("pics/abits.pck") == neutrino::entry_kind::file) {
                m_bonus = data.file("pics/abits.pck");
            }
        }

        // Read later, one at a time, behind a progress bar
        void load_army(int i) {
            neutrino::file_stream s = m_armies[static_cast <std::size_t>(i)].open();
            parse_army(s);
        }

    private:
        neutrino::directory m_terrain;
        std::vector <neutrino::file> m_armies;
        std::optional <neutrino::file> m_bonus;   // handles are never empty: optional when it may be missing
};
```

A `file` also tells its `name()`, the exact name on the disk (`A0.PCK`), for messages, and its
`size()` when the folder was listed.

### Names in any case

Each part of a path is looked up without regard to case. The layer compares names after Unicode
case folding, so `A0.PCK`, `a0.pck` and `A0.pck` are one name, and `STRASSE.DAT` finds
`Straße.dat`. It does not normalise: a precomposed `é` and an `e` followed by a combining accent
stay two names. A name that is not valid UTF-8 folds byte by byte, its ASCII letters only, and is
found by its own bytes in any ASCII case.

Listings report the folded names: `files()` gives `a0.pck` for `A0.PCK` and `strasse.dat` for
`Straße.dat`. Every name they report finds its entry again when passed back to `file()` or
`subdirectory()`. For a message the exact name is `file::name()`.

Two entries can fold to one name, `README` and `Readme` on a Linux disk. A lookup then takes the
one whose exact name is the one asked for, byte for byte; otherwise the first in byte order, here
`README`. The folder logs one warning naming them, and its listings report the name once. A file
and a subfolder of the same name never compete: `file()` looks only at files, `subdirectory()`
only at subfolders, and `exists()`, when both are there, says `file`.

### Paths

A path runs through folders with `/` or `\` between the parts, and is cleaned before it is looked
up: empty parts and `.` parts are dropped, `..` steps back over the part before it, and a part
loses every `.` at its end, as on DOS, where `README.` is `README`. So `"picts\\armies.pck"`,
`"/picts//armies.pck"` and `"picts/../picts/armies.pck"` name one file, and
`data.file("PICTS/ARMIES.PCK")` and `data.subdirectory("picts").file("armies.pck")` find it through
the same listing of `picts`. A path with no parts (`""`, `"/"`, `"."`), or one whose `..` climbs
above the folder it is asked of, names nothing: `exists()` gives `nullopt`, `file()` and
`subdirectory()` throw. A handle never reaches outside its folder.

The names a folder lists are cleaned the same way. An archive unpacked by a tool that kept the
backslashes leaves a file named `DATA\FILE.DAT` on a Linux disk; the layer lists it as the file
`FILE.DAT` in a folder `DATA`, one folder with a real `data` when there is one. A listed name
that climbs above its folder, or names nothing (a file called `...`), is left out, and the
folder's warning names it.

### Reading a file

`file::open()` gives a `file_stream`, and a `file_stream` is an `std::istream`: `read()`,
`gcount()`, `seekg()`, `tellg()`, and every parser that takes an `std::istream`, the engine's
`load_sfx()` and `load_music()` and the game's own. It adds `size()`, the file's size wherever the
position is, and `read_all()`, everything from the position to the end as bytes, for the loaders
that take bytes: `load_image()`, `font::create()`, `load_palette()`.

```cpp
// Loaders that take bytes: read_all()
neutrino::file_stream pal = data.file("terrain0/war2.pal").open();
const neutrino::palette colors = neutrino::load_palette(pal.read_all(), neutrino::palette_encoding::vga6);

// Loaders that take an std::istream: the stream itself
neutrino::file_stream boom = data.file("sound/boom.wav").open();
neutrino::sound_effect sfx = neutrino::load_sfx(boom);  // play() changes it: not const

// A game's own parser: read, seek, and check as with any std::istream
neutrino::file_stream nar = data.file("d01.nar").open();
std::array <char, 32> header{};
nar.seekg(offset);
if (!nar.read(header.data(), header.size())) {
    // fewer than 32 bytes were left: nar.gcount() says how many came
}
```

A stream has one position, which reads, seeks and `read_all()` all move, so a game can read a
header, hand the stream to a parser, and seek again. Seeking past the end fails, whatever the
folder is made of. Bytes from memory are read in place, not copied. A `file_stream` is move-only;
one moved from reads nothing.

### A folder in memory

`directory::make()` gives a builder for a tree of files in memory: an archive the game unpacks
with its own code, or test data. `add_file(name, bytes)` adds a file, `add_subdirectory(name,
builder)` a folder holding what that builder holds, and `build()` gives the tree as a `directory`,
which is looked up as a disk folder is.

```cpp
// A scenario archive, unpacked by the game's own code into a tree in memory
neutrino::directory unpack_scenario(const std::vector <std::uint8_t>& packed) {
    auto scenario = neutrino::directory::make();
    auto pics = neutrino::directory::make();
    for (packed_entry& e : unpack_entries(packed)) {   // the game's format
        if (e.folder == "PICS") {
            pics.add_file(e.name, std::move(e.bytes));
        } else {
            scenario.add_file(e.name, std::move(e.bytes));
        }
    }
    scenario.add_subdirectory("PICS", pics);
    return scenario.build();
}

void load_scenario(const neutrino::directory& scenarios) {
    const neutrino::directory scn = unpack_scenario(scenarios.file("castle.szp").open().read_all());
    neutrino::file_stream map = scn.file("Pics/Map.pic").open();   // any case, as on a disk
}
```

The builder's names are exact: folding is the directory's work, so `add_file("A", ...)` and
`add_file("a", ...)` are two files, and a lookup picks between them as on a disk. The same name
added again replaces the first. A file added as `std::shared_ptr<const std::vector<std::uint8_t>>`
shares those bytes; every `open()` reads them without a copy. `add_subdirectory()` copies the
builder's names, never its bytes, so one builder can be added in several places. `build()` leaves
the builder empty. The tree's `location()` is `memory`.

### A game's own archive

A folder is made of a `directory_source`: the disk's, the memory tree's, or the game's own. A
game that reads an archive format with names implements the four calls of `directory_source`
and hands it to `directory::from()`; everything above, the folding, the paths, the patterns,
then holds inside the archive too.

```cpp
// A flat archive with names: its entries are files, read by extracting them
class pak_source final : public neutrino::directory_source {
    public:
        explicit pak_source(std::shared_ptr <const pak_archive> archive)
            : m_archive(std::move(archive)) {
        }

        [[nodiscard]] std::vector <neutrino::source_entry> list() const override {
            std::vector <neutrino::source_entry> out;
            for (const pak_entry& e : m_archive->entries()) {
                out.push_back({e.name, neutrino::entry_kind::file, e.size});
            }
            return out;
        }

        [[nodiscard]] std::shared_ptr <const neutrino::directory_source>
        subdirectory(const std::string& name) const override {
            throw std::runtime_error(name + " is not a folder of " + location());   // list() gives none
        }

        [[nodiscard]] neutrino::file_stream open(const std::string& name) const override {
            return neutrino::file_stream::from_bytes(
                std::make_shared <const std::vector <std::uint8_t>>(m_archive->extract(name)));
        }

        [[nodiscard]] std::string location() const override {
            return m_archive->name();
        }

    private:
        std::shared_ptr <const pak_archive> m_archive;
};

void open_pak(const neutrino::directory& data) {
    // The archive itself is found and read through the layer; its entries then are too
    neutrino::file_stream packed = data.file("game.pak").open();
    const neutrino::directory pak = neutrino::directory::from(std::make_shared <pak_source>(pak_archive::read(packed)));
    neutrino::file_stream castle = pak.file("Castle.PIC").open();
}
```

A source knows exact names only. `list()` gives one folder's entries, in any order, each name once
per kind, never `.` or `..`; a name holding `\` or `/` is cleaned into folders as on a disk.
`subdirectory()` and `open()` are called only with names `list()` gave, of the right kind, and may
be called again for the same name. A source makes its streams with `file_stream::from_bytes()`,
over bytes it shares, or `file_stream::from_file()`, a file on the disk by its name as written.
`directory::from()` lists the folder at once, and throws `std::invalid_argument` for a null source.
An archive whose entries are found by number, not by name, stays the game's own parser, reading
the archive's `file_stream`.

### Families of files

DOS games number their files: `aam1.pck` to `aam8.pck`, `D01.NAR` to `D09.NAR` with some missing.
A `name_pattern` describes such a family: a name is `[prefix] stem [suffix] [.extension]`, each
part a literal or a class of characters, matched without regard to case. `directory::match()`
gives the folder's files the pattern accepts, sorted, each as a `name_match` whose `name`, folded,
goes straight to `file()`, with the parts it matched beside it.

```cpp
// aam1.pck ... aam8.pck
const auto armies = neutrino::name_pattern::make().prefix_char('a').stem("am").suffix_int_range(1, 8, 1)
                        .extension("pck").build();
for (const neutrino::name_match& m : picts.match(armies)) {
    load_army(std::stoi(m.suffix), picts.file(m.name));
}

// Every NAME.FNT that has its NAME.FIN beside it
const auto fonts = neutrino::name_pattern::make().wildcard_stem().extension("fnt").build();
for (const neutrino::name_match& m : data.match(fonts)) {
    if (data.exists(m.stem + ".fin") == neutrino::entry_kind::file) {
        load_font(data.file(m.name), data.file(m.stem + ".fin"));
    }
}

// Which chapters have speech: D01.NAR ... D09.NAR, some missing
const auto speech = neutrino::name_pattern::make().prefix_char('d').stem("0").suffix_digits(1)
                        .extension("nar").build();
for (const neutrino::name_match& m : data.match(speech)) {
    chapters.insert(std::stoi(m.suffix));
}
```

| Part | Prefix, suffix and extension take | Matches |
|---|---|---|
| A literal | `prefix(s)`, `suffix(s)`, `extension(s)` | That text |
| Digits | `..._digits(n)` | Exactly `n` digits |
| A character | `..._char(c)` | That one character |
| One of | `..._one_of({...})` | One of the literals, the longest that fits |
| A set | `..._char_set("s012")` | One character of the set |
| A range | `..._int_range(min, max, n)` | Exactly `n` digits whose value is in `[min, max]` |

The stem is a literal, `stem(s)`, or `wildcard_stem()`, anything between the prefix and the
suffix, possibly nothing. The extension is what follows the last `.`, unless that `.` begins the name (`.cfg` has none): with an extension part the
name must have one that the part matches whole; without one, any extension or none is accepted,
and reported in `name_match::extension`. A part the pattern lacks is empty in the match. A single
character and the characters of a set match one byte of a name, so they must be ASCII; another
throws `std::invalid_argument`. `name_pattern::accept(name)` tries a single name.

### When something is missing

A lookup that fails throws `std::runtime_error`, and the message names what was asked, what is
missing and where. After the source file and line that the engine puts in front of every message,
it reads:

```text
Cannot find "picts/armies.pck" in /games/w2: no armies.pck in /games/w2/PICTS
Cannot find "readme.txt/x" in memory: readme.txt in memory is a file, not a folder
Cannot find "../x.dat" in /games/w2: the path names nothing inside it
Cannot list /games/w3: No such file or directory
```

| Call | Throws when |
|---|---|
| `directory::open()`, `directory::from()` | The folder cannot be listed |
| `file(path)`, `subdirectory(path)` | A part is missing, a part on the way is a file, the last part is the wrong kind, or the path names nothing inside the folder |
| `exists(path)` | Only when a folder on the way cannot be listed |
| `file::open()` | The source cannot open the file: one deleted from the disk after its folder was listed |
| `file_stream::from_file()` | The file is missing, is not a file, or cannot be opened |

Reading an opened stream throws nothing by itself: as every `std::istream`, a read past the end
sets `failbit` and a failed buffer `badbit`, unless the game asks `exceptions()` for
`std::ios_base::failure`. The builder of a memory tree never throws. A file the game cannot run
without needs no check of its own: a lookup that throws in `ready()` ends the application in
order, with the message, naming the file, in the log. A file that may be missing is asked with
`exists()` first.

## Names outside ASCII

The names the file layer takes and gives are UTF-8 `std::string`s: the paths asked of `exists()`,
`file()` and `subdirectory()`, the names `files()`, `subdirectories()` and `match()` report,
`file::name()` and `location()`. A Windows disk keeps its names in UTF-16; the layer lists them as
UTF-8 and opens each by its own wide path, so every name is found and opens.

`program_folder()` and the root given to `directory::open()` are `std::filesystem::path`s, and the
engine's rule for paths holds there: a narrow string in a path is UTF-8, a literal too, so
`neutrino::program_folder() / "données"` and a path made from the engine's UTF-8 text name the
right folder, and `string()` gives UTF-8 back. Outside Windows that is so already. On Windows,
neutrino's CMake makes it so for an executable that links neutrino directly or through `PUBLIC`
links, built with MSVC or clang-cl: the compiler stores literals as UTF-8 (MSVC is given
`/utf-8`), and the program runs with UTF-8 as its code page (a manifest, which Windows 10 version
1903 and later read). Elsewhere on Windows — an older Windows, MinGW, an executable that reaches
neutrino only through a `PRIVATE` link — narrow strings are read in the ANSI code page.
`<neutrino/user_storage.hh>` states the rule; the player's files follow it too
([Reading and writing](./player-files.md#reading-and-writing)).

## Next

- [The player's files](./player-files.md) — settings, saves and high scores, the files the game
  writes.
- [Step 2: One sprite on screen](../tutorial/step-02-one-sprite.md) — a whole program loading its
  sprite sheet from `program_folder()`.
