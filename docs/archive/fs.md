# fs — the DOS file layer: implementation guide

Status: **designed with the user on 2026-12-22, 2026-12-23 and 2026-12-24, plan approved, every
question decided. Every step of §10 is done (2026-12-24): the layer is built and reviewed, KE
reads its data folder through it, and `assets_design.md` records it.** This guide is the reference for building neutrino's file layer for original DOS game
data: the model, every public type and method, the rules they follow, worked use cases,
compatibility with warlords, the way libvfs fits in later, the files, the tests and the steps.
The wider asset plan (typed loaders, caches, asset groups, background loading) stays in
[`assets_design.md`](../assets_design.md); this layer is its bottom floor.

Sections 1–10 follow the decisions listed in §2.3; §11 records how the open questions closed.

## Contents

1. [Purpose and scope](#1-purpose-and-scope)
2. [Model](#2-model)
3. [Public interface](#3-public-interface)
4. [Behaviour](#4-behaviour)
5. [Use cases](#5-use-cases)
6. [warlords compatibility](#6-warlords-compatibility)
7. [libvfs later](#7-libvfs-later)
8. [Implementation](#8-implementation)
9. [Tests](#9-tests)
10. [Steps](#10-steps)
11. [Open questions](#11-open-questions)

---

## 1. Purpose and scope

### 1.1 Why

neutrino's main purpose is reimplementing old DOS games. DOS file names are case-insensitive;
the files of an installed game reach a Linux or macOS host in whatever case the installer,
the unpacker or the shop chose (`WARLORDS.EXE`, `Warlords.exe`, `ke.rsc`), and the game asks
for them in yet another case (`A00.PAK` beside `init.sav` in Shadow of the Comet's own EXE). A
reimplementation must find a file whatever the case on both sides, walk folders the same way,
read files inside game archives, and find families of numbered files.

warlords solved this in `src/sage/fslayer` (`vfs_directory`, `assets_directory`,
`memory_directory`, `name_template`, `loadable_resource`). This layer is that solution moved into
neutrino, with neutrino's names and a few deliberate changes (§6.3).

### 1.2 Requirements

- **A drop-in for warlords, 100% compatible**: every lookup gives the result warlords' layer
  gives — the same case folding, the same names in listings, the same errors — proven by
  porting warlords' own fslayer tests (§9). warlords itself moves to neutrino later; when it
  does, its use of the layer is a mechanical rename (§6.1).
- **Ready for libvfs** (`~/proj/ares/vfs`): libvfs comes to neutrino later, without significant
  changes to its client API. It becomes one more *source* under this layer (§7); case folding
  stays above it.

### 1.3 In scope, out of scope

| In this epic | Later, or elsewhere |
|---|---|
| `directory`, `file`, `file_stream`, `name_pattern` | overlays and mounts (patches, locales); Luxor keeps its own vfs until then |
| `directory_source`; inside neutrino, the disk and memory sources | `vfs_source` over libvfs (§7) |
| case folding, the same-name rule, paths, sorted listings | loader overloads taking `file` / `file_stream` (`load_image`, `font::create`, …); those taking `std::istream` (`load_sfx`, `load_music`) take a `file_stream` already |
| | writing through `std::ostream` (user storage): its own pass (2026-12-23) |
| KE moved onto the layer | Luxor moved onto the layer |
| warlords' fslayer tests ported | warlords' `text_reader` (stays in warlords) |
| | game archive formats: FGI, SZP (warlords), PAK, CC4, NAR (Shadow) stay in the games |
| | DOS drive paths (`C:\INFOGRAM\...`): the game maps them; saves go to user storage |
| | data location and edition probing (`assets_design.md` AS3) |

---

## 2. Model

### 2.1 Two layers

```
 game code            directory ── file ── file_stream          name_pattern / name_match
                      (DOS lookup: folding, the same-name rule, paths, sorting, caching)
 ─────────────────────────────────────────────────────────────────────────────────────────
 sources (exact)      directory_source:  list() · subdirectory(name) · open(name) · location()
                      disk_source │ memory_source (inside neutrino) │ a game's archive (fgi_source) │ vfs_source (later)
```

- A **source** knows exact names only. It lists one folder, gives the source of a subfolder
  and opens a file as a `file_stream`. It never folds, sorts or splits paths.
- A **`directory`** is a handle onto one folder of a source. It lists the folder once, folds
  the names, applies the same-name rule, answers lookups by name or relative path, and caches
  the subfolders it has opened. Every rule of §4 lives here, once, so every source behaves the
  same — a disk folder, a memory tree, an archive, libvfs.
- A **`file`** is a handle onto one file found in a folder: finding it checked that it exists;
  nothing has been read. **`file::open()`** reads: it gives a **`file_stream`**, which is an
  `std::istream`.

### 2.2 Vocabulary

| Term | Meaning |
|---|---|
| exact name | a name as the source lists it, byte for byte |
| folded name | a name after case folding (§4.1); what listings report and what lookups compare |
| part | one name of a path; `"picts/armies.pck"` has the parts `picts` and `armies.pck` |
| entry | one file or folder in a source's listing (`source_entry`) |
| handle | `directory` or `file`: copyable, cheap, sharing the folder listings inside |
| source | an implementation of `directory_source` |

### 2.3 Decisions

All decided by the user: F1–F20 on 2026-12-22; F5 revised and F21–F32 (the questions Q2–Q13 of
the first draft) on 2026-12-23; F13, F21, F25, F31 and F32 revised and F33–F37 on 2026-12-24; F38
on 2026-12-25.

| # | Decision |
|---|---|
| F1 | "100% compatible" means the same behaviour with neutrino's names, proven by porting warlords' fslayer tests |
| F2 | The layer lives inside neutrino; warlords moves to neutrino later |
| F3 | No OS paths: reading gives a stream; warlords' `path_of_file` / `root_path` call sites move to streams when warlords is ported |
| F4 | Case-insensitive lookup sits above libvfs; libvfs becomes a source built from its existing client calls (reverses `assets_design.md` A1) |
| F5 | One move-only stream type, `file_stream`, for every source, and it **is** an `std::istream` (it derives from it and owns its stream buffer), because the standard type is what parsers take, as `std::filesystem::path` is for paths. SDL-based loaders see it through `sdlpp::from_istream` inside the engine; the fs headers spell no SDL type (revised 2026-12-23; it was: own methods, with an `std::istream` view and an SDL stream view) |
| F6 | Lookups take single names and relative paths with `/` or `\`; each part is resolved case-insensitively |
| F7 | Two entries folding to one name: the exact-case match wins, else the first in byte order; a warning once per folder |
| F8 | Listings and pattern matches are sorted by folded name |
| F9 | Value handles: copyable `directory` and `file`; only `file_stream` is move-only; no smart pointers in game code |
| F10 | Listings return `std::vector` |
| F11 | Sources give exact names; folding, the same-name rule, sorting, path splitting and caching are in the handles |
| F12 | Headers in `include/neutrino/fs/` |
| F13 | Names: `directory`, `file`, `file_stream`; `directory_source`, and inside neutrino `disk_source`, `memory_source`; `name_pattern`, `name_match` (revised 2026-12-24 by F33; the two sources were public) |
| F14 | `directory` methods: `exists`, `subdirectory`, `file`, `files`, `subdirectories`, `match`; `file::open()` gives the stream |
| F15 | Names that are not valid UTF-8 fold byte by byte, ASCII letters only |
| F16 | Folding is utf8proc's, through neutrino-cmake |
| F17 | Game archive formats stay in the games; index-addressed containers are parsed by the game from a stream |
| F18 | Opening is two-step: `file()` checks the file exists, `file::open()` reads |
| F19 | No overlays or mounts in this epic; `text_reader` stays in warlords; loader overloads come later |
| F20 | KE moves onto the layer in this epic; Luxor later |
| F21 | `file_stream` adds `size()` and `read_all()` (the rest as bytes, for the loaders that take bytes) to `std::istream`; a source builds one with `from_bytes`, or `from_file` for a file on disk (F35) (was Q2; `from_file` added 2026-12-24) |
| F22 | A `file` handle tells `name()`, the exact name, and `size()`, from the listing (was Q3) |
| F23 | Where a folder is, for messages: `location()` on `directory` and `directory_source` ("label" would read as a DOS volume label) (was Q4) |
| F24 | A source lists `source_entry {name, kind, size}` (was Q5) |
| F25 | A memory tree's builder has warlords' shape: `add_file` (bytes, or shared bytes), `add_subdirectory`, `build` (was Q6; revised 2026-12-24 by F34: it was `memory_source::builder`, building a `shared_ptr<const memory_source>`) |
| F26 | A pattern match carries the folded `name`, ready for `directory::file()` (was Q7) |
| F27 | Handles are never empty: no default constructor; a member set later is `std::optional<directory>` (was Q8) |
| F28 | `seekg` past the end fails (failbit) for every source (was Q9) |
| F29 | `directory::from(source)` lists at once, as `directory::open(root)` (was Q10) |
| F30 | A Windows name holding a lone surrogate is kept in its three-byte form and folded byte by byte, so it stays listed and opens (was Q11) |
| F31 | File names: this guide `docs/archive/fs.md`; the internal shared state `src/neutrino/fs/folder.*`; the folding and the path and wide-string conversions `src/neutrino/utils/encoding.*`, in `neutrino::utils` (was Q12; revised 2026-12-24: the folding was `src/neutrino/fs/fold.*`) |
| F32 | Paths are cleaned and canonized inside the layer, requests and listed names alike: split at `/` and `\`, empty parts and `.` dropped, `..` a step back, a part's trailing `.` dropped (DOS; every one of them since F37). A request climbing above its folder names nothing; a listed name of several parts becomes folders, merged with real ones of the same folded name; a listed name climbing above its folder is left out with a warning. No Unicode normalisation (was Q13; revised 2026-12-24 by F37: one final `.` was dropped) |
| F33 | The disk and memory sources are inside neutrino (`neutrino::detail`), not public: `directory::open(root)` is the way to a disk folder, `directory::make()` (F34) to a memory tree. `directory_source` stays public for the games' own sources. A factory giving games the disk source itself, to wrap in a source of their own, can come when a game needs one |
| F34 | A memory tree: `directory::make()` gives a `directory::builder`, `name_pattern::make()`'s shape; `add_subdirectory(name, builder)` takes a builder, and `build()` gives the `directory`, so game code holds no smart pointer for it (F9) |
| F35 | `file_stream::from_file(path)`: a file on disk, read in binary by the name as written (no folding); its size is measured when it is opened, and seeking past it fails (F28); throws if the file is missing, not a file, or cannot be opened. The disk source makes its streams with it, so `file_stream` befriends nothing, and the games' own sources can read disk files |
| F36 | Choices made while building the handles (agreed 2026-12-24): `directory::from(nullptr)` throws `std::invalid_argument`; a source whose `subdirectory()` gives no source throws `std::runtime_error` when that folder is entered; a folder the layer makes alone is at its parent's location plus `/` and its name (`memory/DATA`); when real folders fold alike, the entries the layer places join whichever one a lookup picks; `directory::builder` has no public default constructor (a builder can be copied), `directory::make()` is the way to one |
| F37 | Cleaning drops every final `.` of a part, as Windows does, not one; a part of three dots or more is dots only and goes as a whole, as `.` does (listed, it is left out with the warning). So a cleaned part never ends in `.`, and every name `files()`, `subdirectories()` and `match()` report is found again by it (F26). DOS names never end in `.`: warlords is unaffected (was Q14, 2026-12-24; revises F32) |
| F38 | A one-character part and the characters of a set must be ASCII; a non-ASCII one throws `std::invalid_argument` from the builder method that takes it. Both match one byte of a name, and only an ASCII character is one byte in UTF-8: a set holding `é` took either of its two bytes alone. A non-ASCII character is matched whole, and folded, by a literal or `one_of`. warlords' patterns are ASCII: unaffected (2026-12-25, found by the comment review) |

---

## 3. Public interface

Everything is in namespace `neutrino`, exported with `NEUTRINO_EXPORT`, and follows neutrino's
error convention: a failure throws `std::runtime_error` (failsafe's `THROW_RUNTIME`) carrying
what was asked, what is missing and where. Reading an opened `file_stream` is the exception: it
reports as every `std::istream` does (§4.6). Every name here is decided (§2.3).

### 3.1 `fs/directory_source.hh` — the source interface

```cpp
namespace neutrino {
    /// What an entry of a folder is.
    enum class entry_kind { file, directory };

    /// One entry of a source's folder, as the source lists it.
    struct source_entry {
        std::string   name;   ///< The exact name (UTF-8 when the source has it so; any bytes otherwise)
        entry_kind    kind;
        std::uint64_t size;   ///< Bytes of a file; 0 for a folder
    };

    /// One folder of game data, by exact names: a disk folder, a memory tree, a game archive,
    /// libvfs. A directory handle lists it once and does every lookup itself (fs.md §2.1).
    class NEUTRINO_EXPORT directory_source {
        public:
            virtual ~directory_source();

            /// The folder's entries, in any order, each name once per kind. Never "." or "..".
            [[nodiscard]] virtual std::vector <source_entry> list() const = 0;

            /// The source of the subfolder @p name, a name list() gave as a directory.
            [[nodiscard]] virtual std::shared_ptr <const directory_source>
            subdirectory(const std::string& name) const = 0;

            /// The file @p name, a name list() gave as a file, opened for reading.
            [[nodiscard]] virtual file_stream open(const std::string& name) const = 0;

            /// Where this folder is, for messages: an OS path, "memory", "W2DS.FGI".
            [[nodiscard]] virtual std::string location() const = 0;
    };
}
```

The contract a source keeps:

- `list()` gives exact names, as the source has them, separators and dots included: the
  directory cleans them (§4.4). A file and a folder may share a name (they are kept apart,
  §4.3). Two entries of one kind never share an exact name.
- `subdirectory()` and `open()` are called only with names `list()` gave, of the right kind. A
  source throws if the thing has gone since (a file deleted on disk).
- A source may be shared by many handles and called again for the same name; it keeps no
  per-call state that a second call would break.
- Sources are not required to be thread-safe (§4.8).

### 3.2 The disk source — a folder on disk, inside neutrino

Internal (F33), in `src/neutrino/fs/directory_sources/disk_source.hh`; `directory::open(root)` makes one.

```cpp
namespace neutrino::detail {
    /// A folder of the host's file system.
    class disk_source final : public directory_source {
        public:
            /// The folder @p root, made absolute. Nothing is read until list().
            explicit disk_source(const std::filesystem::path& root);

            [[nodiscard]] std::vector <source_entry> list() const override;
            [[nodiscard]] std::shared_ptr <const directory_source>
            subdirectory(const std::string& name) const override;
            [[nodiscard]] file_stream open(const std::string& name) const override;
            [[nodiscard]] std::string location() const override;   ///< root, as UTF-8
    };
    // (The overrides are private: the layer reaches them through directory_source.)
}
```

- The root is made absolute and cleaned lexically (`games/./w2/` gives `<current folder>/games/w2`),
  reading nothing.
- Lists with `std::filesystem::directory_iterator`. An entry is a directory when
  `is_directory()` says so — following symbolic links, as warlords does — and a file otherwise:
  a device, a pipe, a broken link and an entry whose status cannot be read are files too. A
  regular file has its size; any other file has 0, and opening it throws.
- Exact names: on POSIX the file name's own bytes (valid UTF-8 or not); on Windows the UTF-16
  name converted to UTF-8 with `utils::wchar_to_utf8` (a lone surrogate is written in its
  three-byte form, so the name stays unique and folds byte by byte; §4.1).
- `list()` remembers each name's `std::filesystem::path`, so `open()` and `subdirectory()` never
  convert a name back. A second `list()` replaces what the first remembered; a name the last
  `list()` did not give opens nothing (`Cannot find <location>/<name>: the folder's listing has no
  such name`).
- `open()` opens the remembered path with `file_stream::from_file` (§3.6). The path is wide on
  Windows, so every name opens. Files packed inside an Android app
  are not reachable this way (only through SDL); original DOS game data is not shipped so.
- `list()` throws when the folder cannot be listed (missing, not a folder, no permission):
  `Cannot list <location>: <cause>`.
- `location()` is the root through `utils::path_to_utf8`: its own bytes on POSIX,
  `wchar_to_utf8` of it on Windows.

### 3.3 `directory::make()` — a tree in memory

```cpp
namespace neutrino {
    /// A tree of files in memory, built name by name: an archive unpacked by the game, test data.
    class NEUTRINO_EXPORT directory::builder {
        public:
            /// The file @p name holding @p bytes; the same name again replaces it.
            builder& add_file(std::string name, std::vector <std::uint8_t> bytes);
            /// The file @p name sharing @p bytes: every open() reads them without a copy.
            builder& add_file(std::string name,
                              std::shared_ptr <const std::vector <std::uint8_t>> bytes);
            /// The subfolder @p name, holding what @p folder holds now; the same name again
            /// replaces it.
            builder& add_subdirectory(std::string name, const builder& folder);
            /// The tree, as a folder handle, listed at once. Leaves the builder empty.
            [[nodiscard]] directory build();
    };
}
```

- `directory::make()` (§3.4) gives an empty builder, as `name_pattern::make()` does (§3.7); it is
  the only way to one, as the builder has no public default constructor (F36). A builder can be
  copied.
- Names are exact (folding is the handle's work, F11). `add_file("A")` and `add_file("a")` are
  two files; a lookup chooses between them by the same-name rule (§4.3).
- Every `open()` of a file shares its bytes: no copy, as warlords' `memory_resource`. The
  builder holds the bytes shared too, so `add_subdirectory` copies the tree's names, never its
  bytes, and one builder can be added in several places.
- `build()` never throws (§4.6). Under the handle is the internal `detail::memory_source`
  (§8.2), whose `location()` is `"memory"`.

### 3.4 `fs/directory.hh` — a folder handle

```cpp
namespace neutrino {
    /// A folder of game data, looked up as DOS does: names in any case (fs.md §4). Copyable; the
    /// copies share one listing. Keeps its source alive.
    class NEUTRINO_EXPORT directory {
        public:
            /// The folder @p root on disk, listed now. Throws if it is missing, not a folder, or
            /// cannot be listed.
            [[nodiscard]] static directory open(const std::filesystem::path& root);

            /// The folder @p source gives, listed now. Throws if listing it fails, and
            /// std::invalid_argument if @p source is null.
            [[nodiscard]] static directory from(std::shared_ptr <const directory_source> source);

            /// A tree in memory, to build (§3.3).
            class builder;
            [[nodiscard]] static builder make();

            /// What @p path names: a file, a folder, or nothing. Never throws for a name that is
            /// missing; throws only when a folder on the way cannot be listed.
            [[nodiscard]] std::optional <entry_kind> exists(std::string_view path) const;

            /// The folder @p path. Throws if a part is missing or the last part is a file.
            [[nodiscard]] directory subdirectory(std::string_view path) const;

            /// The file @p path, found but not read. Throws if a part is missing or the last part
            /// is a folder.
            [[nodiscard]] neutrino::file file(std::string_view path) const;

            /// The folded names of the folder's files, sorted, each once.
            [[nodiscard]] std::vector <std::string> files() const;

            /// The folded names of the folder's subfolders, sorted, each once.
            [[nodiscard]] std::vector <std::string> subdirectories() const;

            /// The folder's files that @p pattern accepts, sorted by folded name.
            [[nodiscard]] std::vector <name_match> match(const name_pattern& pattern) const;

            /// Where the folder is, for messages (the source's location()).
            [[nodiscard]] std::string location() const;
    };
}
```

- Not default-constructible: a `directory` always names a folder. A member set later is a
  `std::optional<directory>`.
- A move copies: there is no move constructor or assignment, so the handle moved from still names
  its folder (F27). The same holds for `file`.
- `file(...)` returns `neutrino::file`, spelled qualified inside the class: the member function
  `file` hides the type's unqualified name there.
- `files()`, `subdirectories()` and `match()` look at this folder only, never below it.

### 3.5 `fs/file.hh` — a file handle

```cpp
namespace neutrino {
    /// A file found in a directory: it existed when it was found; nothing is read until open().
    /// Copyable; keeps its folder's source alive.
    class NEUTRINO_EXPORT file {
        public:
            /// The file's contents, from the start. Throws if the source cannot open it.
            [[nodiscard]] file_stream open() const;

            /// The exact name on the source ("WAR2.PAL"), for messages.
            [[nodiscard]] const std::string& name() const noexcept;

            /// The file's size when its folder was listed.
            [[nodiscard]] std::uint64_t size() const noexcept;
    };
}
```

- Each `open()` gives a new stream at position 0; a file can be opened any number of times.
- Handles only come from `directory::file()`; there is no public constructor.

### 3.6 `fs/file_stream.hh` — reading

```cpp
namespace neutrino {
    /// The bytes of one opened file, as an std::istream: read(), gcount(), seekg(), tellg(), and
    /// every parser that takes an std::istream (load_sfx, KE's, warlords'). Move-only; owns its
    /// stream buffer.
    class NEUTRINO_EXPORT file_stream : public std::istream {
        public:
            file_stream(file_stream&&) noexcept;
            file_stream& operator=(file_stream&&) noexcept;
            ~file_stream() override;

            /// The file's size in bytes, wherever the position is.
            [[nodiscard]] std::uint64_t size() const;

            /// Everything from the position to the end, as bytes: for the loaders that take
            /// bytes (load_image, font::create, load_palette). The position is then the end.
            [[nodiscard]] std::vector <std::uint8_t> read_all();

            // For sources (§3.1):
            /// Bytes in memory, shared, not copied.
            [[nodiscard]] static file_stream
            from_bytes(std::shared_ptr <const std::vector <std::uint8_t>> bytes);

            /// The file @p path on disk, read in binary, by the name as written (no case folding:
            /// that is directory's work). Its size is the one it has now; seeking past it fails.
            /// Throws if the file is missing, is not a file, or cannot be opened.
            [[nodiscard]] static file_stream from_file(const std::filesystem::path& path);
    };
}
```

- It is an `std::istream`: reading, seeking and their errors are the standard's (§4.6, §4.7). A
  binary read is `s.read(reinterpret_cast<char*>(p), n)`, checked with `gcount()` or the stream's
  state.
- `file_stream` is the only byte type the layer gives. A source builds it with `from_bytes`, as
  the memory tree does, or with `from_file`, as the disk source does (F35); `vfs_source` (§7)
  will over a buffer calling libvfs, inside neutrino.
- `from_file` opens the path as written, exactly: it is how a source reads a file it has found,
  and finding is the source's and the directory's work. Its buffer is a `std::filebuf` that
  refuses positions past the size the file had when it was opened; a file that grows later is
  read up to that size, by `read_all()` too.
- SDL-based loaders inside the engine read it through `sdlpp::from_istream(stream)`, which reads
  the stream's buffer; nothing in the fs headers names an SDL type.

### 3.7 `fs/name_pattern.hh` — families of files

```cpp
namespace neutrino {
    /// A name a pattern accepted, in parts. Every string is folded.
    struct name_match {
        std::string name;        ///< the whole name, folded: pass it to directory::file()
        std::string prefix;
        std::string stem;
        std::string suffix;
        std::string extension;   ///< after the last '.', without it

        constexpr auto operator<=>(const name_match&) const = default;
    };

    /// A file-name pattern: [prefix] stem [suffix] [.extension], each part literal or a class of
    /// characters, matched without regard to case.
    class NEUTRINO_EXPORT name_pattern {
        public:
            class builder;
            [[nodiscard]] static builder make();

            /// The parts of @p name if the pattern accepts it.
            [[nodiscard]] std::optional <name_match> accept(std::string_view name) const;
    };

    class NEUTRINO_EXPORT name_pattern::builder {
        public:
            builder& prefix(const std::string& s);              ///< a literal
            builder& prefix_digits(int num_digits);             ///< exactly that many digits
            builder& prefix_char(char c);                       ///< one character
            builder& prefix_one_of(std::vector <std::string> options);  ///< the longest that fits
            builder& prefix_char_set(const std::string& allowed);       ///< one of these characters
            builder& prefix_int_range(int min_value, int max_value, int num_digits);
            builder& clear_prefix();

            builder& stem(std::string s);                       ///< a literal stem
            builder& wildcard_stem();                           ///< any stem, possibly empty

            builder& suffix(const std::string& s);
            builder& suffix_digits(int num_digits);
            builder& suffix_char(char c);
            builder& suffix_one_of(std::vector <std::string> options);
            builder& suffix_char_set(const std::string& allowed);
            builder& suffix_int_range(int min_value, int max_value, int num_digits);
            builder& clear_suffix();

            builder& extension(const std::string& s);
            builder& extension_digits(int num_digits);
            builder& extension_char(char c);
            builder& extension_one_of(std::vector <std::string> options);
            builder& extension_char_set(const std::string& allowed);
            builder& extension_int_range(int min_value, int max_value, int num_digits);
            builder& clear_extension();

            [[nodiscard]] name_pattern build() const&;
            [[nodiscard]] name_pattern build() &&;
    };
}

template<> struct std::hash <neutrino::name_match>;   // as warlords' hash of result_t
```

The builder is warlords' `name_template::builder`, method for method; the matching rules are
in §4.9. As `directory::builder`, it has no public default constructor: `name_pattern::make()` is
the way to one. The hash mixes every field of `name_match`, the `name` too. A one-character part
and a set take ASCII characters only (F38).

---

## 4. Behaviour

### 4.1 Folding

`utils::utf8_casefold(name)`, in `src/neutrino/utils/encoding.hh` (F31):

1. **Valid UTF-8**: utf8proc's case folding, `utf8proc_map(…, UTF8PROC_CASEFOLD)`, with no other
   flag — no normalisation, so a precomposed `é` and `e` + combining accent stay different, as
   in warlords. Full folding: `ß` folds to `ss`, `ẞ` too. utf8proc is pinned to **2.11.3**, the
   copy warlords bundles, so the Unicode tables are the same.
2. **Not valid UTF-8** (or any utf8proc error): byte by byte; `A`–`Z` become `a`–`z`, every
   other byte stays. Each such name is reachable by its own bytes in any ASCII case.
   (warlords folded every such name to an empty key, so they collided.)
3. The empty name folds to the empty name.

Requests are folded the same way, part by part. utf8proc's output is valid UTF-8 and byte
folding keeps an invalid name invalid, so a valid name and an invalid one never fold to the same
key: an invalid name is found by a request with the same bytes, its ASCII letters in any case.

### 4.2 Listing, caching, lifetime

- `directory::open(root)` and `directory::from(source)` list the folder at once: a missing root
  throws there, as warlords' `assets_directory` constructor does.
- A subfolder is listed the first time a lookup goes into it; its parent's listing remembers
  it, so every later lookup and every copy of every handle shares that one listing (warlords:
  `m_cache`).
- A listing is never refreshed: a file created after its folder was listed is not seen. Open the
  root again to see the folder as it is now.
- Handles share ownership of what they use: a `file` keeps its folder's listing and source
  alive after every `directory` handle is gone; a `file_stream` keeps its bytes or its open file
  alive after the `file` is gone.

### 4.3 The same-name rule

A folder has two indexes — files, and subfolders — each from folded name to the entries that
fold to it. A file and a subfolder with the same folded name never compete: `file()` looks only
at files, `subdirectory()` only at subfolders, and `exists()` says `file` when both are there
(warlords' order).

When one index holds several entries for the folded name of a request:

1. the entry whose exact name, cleaned (§4.4), equals the request part byte for byte wins;
2. otherwise the entry whose exact name is first in byte order (`std::string`'s `<`).

The exact names are compared as listed, not cleaned: `./readme` (0x2E) comes before `README`.
When several entries' cleaned names equal the request part, the first of them in that order wins.

When a folder is listed and any folded name holds more than one entry of a kind, or an entry
is left out (§4.4), one warning is logged (`LOG_WARN`) for that folder, naming those names. Listings report each folded name
once.

Example: a folder with `README` and `Readme`. `file("README")` is `README` and `file("Readme")`
is `Readme` (exact case); `file("readme")` is `README` (no exact match, and `README` comes first in
byte order: `'E'` is 0x45, `'e'` 0x65); `files()` reports `readme` once.

### 4.4 Paths: cleaned and canonized

The layer cleans every path itself, the paths game code asks for and the names sources list
alike (F32), so game code passes what it has: a name from a DOS table, a path with `\`, a name
with a trailing dot.

**Cleaning a path** gives its parts:

1. it splits at `/` and `\`; empty parts are dropped, so `"a//b"`, `"/a/b"` and `"a\\b\\"` are
   `a`, `b`;
2. a part `.` is dropped; a part `..` steps back over the part before it, so
   `"picts/../data/x.dat"` is `data`, `x.dat`;
3. any other part loses every final `.`, as in DOS, where `README.` is `README` (an empty
   extension), and as Windows does, where `README..` is `README` too (F37). This comes after
   step 2: a part of three dots or more is dots only, so it goes as a whole, as `.` does, and
   `a/.../b` is `a`, `b`. A cleaned part never ends in `.`, so every name `files()`,
   `subdirectories()` and `match()` report is found again by it (F26).

**A request** (`exists`, `subdirectory`, `file`) is cleaned, then:

- every part is a name, looked up with §4.1 and §4.3;
- every part but the last must be a subfolder; the last is a file for `file()`, a folder for
  `subdirectory()`, either for `exists()`;
- a path with no parts (`""`, `"/"`, `"."`) names nothing, and neither does one whose `..`
  climbs above the folder it is asked from: `exists` gives nothing, `file` and `subdirectory`
  throw — as warlords' lookups of `""`. A handle never reaches outside its folder.

**An entry name a source lists** is cleaned the same way:

- a name of one part is the entry, under its cleaned name (`README.` on a Linux disk is the file
  `README`);
- a name of several parts, `DATA\FILE.DAT` (a DOS archive unpacked by a tool that kept the
  backslashes; an archive source listing `PICS/CASTLE.PIC` flat), is the entry `FILE.DAT` in a
  folder `DATA` of this folder. Such folders are made by the layer; a real folder of the same
  folded name and they are one folder, holding the entries of both, and the same-name rule
  (§4.3) applies inside it. When real folders fold alike (`DATA`, `Data`), the entries the layer
  places join whichever one a lookup picks by that rule. A folder the layer makes with no real
  one is at its parent's location plus `/` and its name, the first of its spellings in byte order
  (`memory/DATA`) (F36). Opening such an entry asks the source that listed it for its whole
  exact name;
- a name that cleans to no parts, or whose `..` climbs above the folder, is left out, with the
  folder's warning (§4.3) naming it: an archive cannot place a file outside itself.

`root.file("PICTS/ARMIES.PCK")` and `root.subdirectory("picts").file("armies.pck")` find the same
file and share the same cached listing of `picts`. warlords never passes a separator, a dot part
or a trailing dot, so its results do not change.

There is no Unicode normalisation: a precomposed `é` and `e` + a combining accent stay different
names, as in warlords (§4.1).

### 4.5 Listings and order

`files()`, `subdirectories()` and `match()` report folded names, sorted in byte order of the
folded name — the same order on every platform and run. They cover this one folder.

### 4.6 Errors

| Call | Throws `std::runtime_error` when | Message names |
|---|---|---|
| `directory::open`, `directory::from` | the folder cannot be listed | the root / location and the cause |
| `directory::from(nullptr)` | never: it throws `std::invalid_argument` (F36) | — |
| entering a subfolder (`subdirectory`, `file`, `exists` on the way) | its source's `subdirectory()` gives no source (F36) | the subfolder's name, the folder's location |
| `subdirectory(path)` | a part is missing; a part on the way or the last one is a file | the path asked, the part, the folder's location |
| `file(path)` | a part is missing; a part on the way is a file; the last part is a folder | the same |
| `exists(path)` | only when a folder on the way cannot be listed | the folder's location and the cause |
| `file::open()` | the source cannot open the file | the file's name, the location, the cause |
| `file_stream::from_file` | the file is missing, is not a file (a folder, a device), or cannot be opened | the path and the cause: `Cannot open <path>: no such file` |
| `file_stream` reading and seeking | never by itself: as every `std::istream`, failbit (a read past the end, a failed `seekg`) and badbit (the buffer failed), unless the caller asks `exceptions()` for `std::ios_base::failure` | — |
| `directory::builder` | never | — |

warlords' messages read `"<name> not found inside <root>"`, `"<name> is file and not directory"`,
`"<name> is a directory inside <root>"`; neutrino's say the same things in its own wording. The
condition and the type are what is compatible, not the text.

### 4.7 Streams

- A `file_stream` has the one position of an `std::istream`: `read`, `get`, `seekg`, `tellg`,
  `read_all()` and an SDL loader reading it through `sdlpp::from_istream` all move it. So code
  may read a header, hand the stream to a parser, then `seekg` again.
- The buffer under it: a `std::filebuf` for a disk file; for memory bytes, a `std::streambuf`
  over the shared bytes, read in place (no copy). Both seek both ways (`seekg`, `tellg`).
- Seeking past the end fails (failbit) for every source (F28): the disk buffer refuses a
  position past the size, as the memory buffer does.
- A byte is put back (`putback`, `unget`) only over the same byte, for every source: the bytes
  never change. `std::filebuf` alone would keep a different byte in its buffer and give it back
  (libstdc++), and steps back over a refill on some standard libraries and not on others; the
  layer's buffers do neither (2026-12-24).

### 4.8 Threads

Not thread-safe, as warlords' layer is not: one thread at a time uses a tree of handles and the
streams from it. Background loading (`assets_design.md` AS6) will decide what it needs.

### 4.9 Pattern matching

`name_pattern::accept(name)` — warlords' `name_template::accept`, unchanged except for folding
(§4.1) and the `name` field:

1. The name is folded.
2. The extension is what follows the **last** `.`; a name with no `.`, a `.` first (`.hidden`) or
   a `.` last has no extension.
3. If the pattern has an extension part, the name must have an extension that the part matches
   **whole**; otherwise any extension, or none, is accepted and reported.
4. The base (before the extension) must be matched whole by: the prefix part if any, then the
   stem, then the suffix part if any.
   - A literal stem must appear exactly there.
   - A wildcard stem takes everything between the prefix and the suffix; with a suffix part it
     is greedy — the suffix is tried from the right end leftwards and the first that ends the
     base wins. It may be empty.
5. The parts: a literal (folded at build); one ASCII character (lower-cased at build); exactly
   *n* digits; one of several literals (the **longest** that fits wins); one character of a set
   of ASCII characters (lower-cased at build); exactly *n* digits whose value is in
   `[min, max]`. A non-ASCII character for those two throws (F38): each matches one byte.
6. The result carries the folded name and each matched part; parts the pattern lacks are empty,
   except the extension (rule 3).

`directory::match(p)` applies `p.accept` to every folded file name of the folder and returns the
accepted ones, sorted by name.

---

## 5. Use cases

Short and focused; each shows the calls, not a whole program.

### 5.1 Open a data folder and read a file

```cpp
#include <neutrino/fs/directory.hh>

const neutrino::directory root = neutrino::directory::open(data_folder);
neutrino::file_stream pal = root.subdirectory("terrain0").file("war2.pal").open();
const std::vector <std::uint8_t> bytes = pal.read_all();   // TERRAIN0/WAR2.PAL on disk, any case
```

### 5.2 A path, or folder by folder

```cpp
const neutrino::file armies = root.file("picts/armies.pck");   // PICTS\ARMIES.PCK

const neutrino::directory picts = root.subdirectory("Picts");  // the same cached listing
for (const std::string& name : picts.files()) {                // folded, sorted: "armies.pck", ...
    LOG_INFO("picts:", name);
}
```

### 5.3 Edition detection

```cpp
// Illustrative: an install is recognised by the files it has, in whatever case it has them.
edition detect(const neutrino::directory& root) {
    using neutrino::entry_kind;
    if (root.exists("w2ds/w2ds.fgi") == entry_kind::file)  return edition::w2_deluxe;
    if (root.exists("wsstart") == entry_kind::directory)   return edition::w2_scenario_builder;
    if (root.exists("terrain0/war2.pal") == entry_kind::file) return edition::w2;
    if (root.exists("warlords.exe") == entry_kind::file)   return edition::w1;
    return edition::unknown;
}
```

### 5.4 Families of files

```cpp
// Every font: NAME.FNT, with its NAME.FIN beside it when there is one
const auto fnt = neutrino::name_pattern::make().wildcard_stem().extension("fnt").build();
for (const neutrino::name_match& m : root.match(fnt)) {
    const std::string fin = m.stem + ".fin";
    if (root.exists(fin) == neutrino::entry_kind::file) {
        fonts.push_back({root.file(m.name), root.file(fin)});   // handles: read when loaded
    }
}

// Players 0-8 and 's': 0PLAYER, ..., 8PLAYER, SPLAYER
const auto players = neutrino::name_pattern::make().prefix_char_set("s012345678").stem("player").build();

// Tracks 00-23: 00TRACK.xxx ... 23TRACK.xxx
const auto tracks = neutrino::name_pattern::make().prefix_int_range(0, 23, 2).stem("track").build();
```

### 5.5 A load list: find now, read later

```cpp
// discover(): cheap — finds the files, keeps the handles
const neutrino::directory terrain = root.subdirectory("terrain0");
for (int i = 0; i < 9; ++i) {
    manifest.add("army " + std::to_string(i), terrain.file("a" + std::to_string(i) + ".pck"));
}

// later, one step at a time behind a progress bar
for (const auto& step : manifest) {
    neutrino::file_stream s = step.source.open();
    parse_army(s);
}
```

### 5.6 Optional files and folders

```cpp
if (root.exists("pics") == neutrino::entry_kind::directory) {
    const neutrino::directory pics = root.subdirectory("pics");
    if (pics.exists("abits.pck") == neutrino::entry_kind::file) {
        bonus_icons = load_bonus_icons(pics.file("abits.pck"));
    }
}
```

### 5.7 An archive unpacked into memory (SZP-style)

```cpp
// The archive is found and read through the layer, unpacked by the game's code into a tree in
// memory, and walked like any folder.
neutrino::directory unpack_szp(std::vector <std::uint8_t> packed) {
    auto scenario = neutrino::directory::make();
    auto pics = neutrino::directory::make();
    for (const szp_entry& e : szp_entries(packed)) {                 // the game's format
        auto bytes = szp_inflate(packed, e);
        if (e.folder == "PICS") pics.add_file(e.name, std::move(bytes));
        else scenario.add_file(e.name, std::move(bytes));
    }
    scenario.add_subdirectory("PICS", pics);
    return scenario.build();
}

const auto szp = neutrino::name_pattern::make().wildcard_stem().extension("szp").build();
for (const neutrino::name_match& m : scenarios.match(szp)) {
    const neutrino::directory scn = unpack_szp(scenarios.file(m.name).open().read_all());
    load_scenario(scn, m.stem);   // scn.file("scenario.scn"), scn.subdirectory("pics"), ...
}
```

### 5.8 A game's archive format as a source (FGI-style)

```cpp
// A flat archive with names: listed as files, read by extracting.
class fgi_source final : public neutrino::directory_source {
    public:
        explicit fgi_source(std::shared_ptr <const fgi_archive> archive)
            : m_archive(std::move(archive)) {
        }

        std::vector <neutrino::source_entry> list() const override {
            std::vector <neutrino::source_entry> out;
            for (const auto& e : m_archive->entries()) {
                out.push_back({e.name, neutrino::entry_kind::file, e.size});
            }
            return out;
        }

        std::shared_ptr <const neutrino::directory_source>
        subdirectory(const std::string& name) const override {
            THROW_RUNTIME(name, " is not a folder of ", location());   // list() gives none
        }

        neutrino::file_stream open(const std::string& name) const override {
            return neutrino::file_stream::from_bytes(
                std::make_shared <const std::vector <std::uint8_t>>(m_archive->extract(name)));
        }

        std::string location() const override { return m_archive->name(); }

    private:
        std::shared_ptr <const fgi_archive> m_archive;
};

// The archive file itself is found case-insensitively and read through the layer:
neutrino::file_stream fgi = root.file("w2ds/w2ds.fgi").open();
const neutrino::directory deluxe =
    neutrino::directory::from(std::make_shared <fgi_source>(fgi_archive::read(fgi)));
neutrino::file_stream pic = deluxe.file("Castle.PIC").open();   // any case, as any folder
```

### 5.9 Random access in a large file (Shadow of the Comet's speech)

```cpp
// D0n.NAR: a table of u32 offsets, then VOC clips; 47 MB, read by seeking. Stays open for the
// chapter.
neutrino::file_stream nar = shadow.file("D0" + std::to_string(chapter) + ".NAR").open();
const std::vector <std::uint32_t> slots = read_nar_table(nar);   // the game's parser

nar.seekg(slots[line]);
std::array <char, 32> header{};
if (!nar.read(header.data(), header.size())) { /* truncated: gcount() bytes came */ }
```

### 5.10 Constructed names and containers by index (Shadow of the Comet)

```cpp
// The EXE patches digits and letters into names: A0m.PAK, R0m.CC4, and T.CC4 whose letter is
// the language ("TESDI"). The folder holds them in upper case; the lookups are any case.
neutrino::file_stream room_pak = shadow.file("a0" + std::to_string(module) + ".pak").open();
neutrino::file_stream text = shadow.file(std::string(1, "tesdi"[language]) + ".cc4").open();

// PAK entries are addressed by index, and their names repeat (DUMMY.VA2 140 times): the game
// parses the PAK from the stream; the layer only found and opened it.
const pak_archive pak = pak_archive::read(room_pak);   // the game's format
const std::vector <std::uint8_t> background = pak.extract(2 * b);

// Which chapters have speech (D06.NAR is missing):
const auto nar = neutrino::name_pattern::make().prefix_char('d').stem("0").suffix_digits(1).extension("nar").build();
for (const neutrino::name_match& m : shadow.match(nar)) {
    chapters_with_speech.insert(std::stoi(m.suffix));
}
```

### 5.11 Two programs, two folders, never merged

```cpp
// SHADOW.EXE reads SHADOW\, MUSEUM.EXE reads MUSEE\, under the same file names.
const neutrino::directory cd = neutrino::directory::open(cd_root);
const neutrino::directory game = cd.subdirectory("shadow");
const neutrino::directory museum = cd.subdirectory("musee");
```

### 5.12 Saves are not here

Saves and settings go to user storage (`user_storage.hh`, 2026-12-20), not to the data layer: a
game maps its DOS paths there itself.

```cpp
// C:\INFOGRAM\SHADOW.CD\CTU3.SAV
const std::optional <std::vector <std::uint8_t>> save = neutrino::read_user_file("saves/ctu3.sav");
// A new game reads INIT.SAV from the read-only data:
const std::vector <std::uint8_t> init = game.file("init.sav").open().read_all();
```

### 5.13 KE

```cpp
// `ke <data folder>`: ke.rsc is found in that folder whatever its case.
void krypton_egg::ready() {
    const std::filesystem::path folder = arguments().size() == 1
                                             ? std::filesystem::path(arguments().front())   // UTF-8
                                             : std::filesystem::path(default_data_folder);
    const neutrino::directory data = neutrino::directory::open(folder);
    neutrino::file_stream rsc = data.file("ke.rsc").open();
    auto res = rs::parse(rsc);
    // ... as today
}
```

A folder that is missing, or one without `ke.rsc`, throws from `ready()`; the application ends
in order and logs the message (R57), which names the folder, and `ke.rsc` when that is what is
missing.

### 5.14 Tests with a memory tree

```cpp
const neutrino::directory root = neutrino::directory::make()
    .add_file("WAR2.PAL", palette_bytes)
    .add_subdirectory("Terrain0", neutrino::directory::make().add_file("A0.PCK", army))
    .build();

CHECK(root.exists("terrain0/a0.pck") == neutrino::entry_kind::file);
CHECK(root.files() == std::vector <std::string>{"war2.pal"});
CHECK(root.file("war2.pal").open().read_all() == palette_bytes);
```

---

## 6. warlords compatibility

### 6.1 Mapping

| warlords (`warlords::sage`) | neutrino |
|---|---|
| `vfs::from_path(root)` | `directory::open(root)` |
| `vfs_directory`, `assets_directory` | `directory` (over the disk source, inside neutrino) |
| `memory_directory`, `memory_directory::builder` | `directory`, `directory::make()` → `directory::builder` |
| `fgi_directory` | an `fgi_source` in warlords (§5.8) |
| `szp_archive::inflate()` → `memory_directory` | → a `directory` built in memory (§5.7) |
| `exists(name)` → `std::optional<entry_t>` | `exists(path)` → `std::optional<entry_kind>` |
| `entry_t::File`, `entry_t::Directory` | `entry_kind::file`, `entry_kind::directory` |
| `load(name)`, `load_subdir(name)` | `subdirectory(path)` |
| `open(name)` → `std::unique_ptr<loadable_resource>` | `file(path)` → `file` |
| `loadable_resource::load()` → `std::unique_ptr<std::istream>` | `file::open()` → `file_stream`, an `std::istream` |
| `fs_resource`, `memory_resource` | `file_stream`, over a `std::filebuf` or over shared bytes |
| `match_files(nt)` → `unordered_map<result_t, std::string>` | `match(pattern)` → `std::vector<name_match>` (`.name` is the map's value) |
| `for_each_file(f)`, `for_each_directory(f)` | `files()`, `subdirectories()` |
| `name_template`, `name_template::make()`, `result_t` | `name_pattern`, `name_pattern::make()`, `name_match` |
| `path_of_file`, `path_of`, `root_path` | none (F3) |
| `tools::utf8_casefold`, `utf8_to_lower`, `filename_to_lower` | the same names in `neutrino::utils` (`src/neutrino/utils/encoding.hh`), internal |
| `text_reader` | stays in warlords |

### 6.2 The same

- Case folding of every valid UTF-8 name (utf8proc 2.11.3, `UTF8PROC_CASEFOLD` only).
- Folded names in listings and pattern matches.
- `exists()` says `file` when a file and a folder share a name; `file()` and `subdirectory()`
  see only their kind.
- Errors: the same conditions throw (a missing root, a missing name, a file asked as a folder
  and the reverse); `exists()` does not throw for a missing name.
- The root is listed when it is opened; subfolders when first entered, then cached and shared.
- Listings are not refreshed.
- `name_pattern` accepts and splits exactly what `name_template` does.
- Memory files are shared, never copied, on every open.

### 6.3 What differs, and why

| | warlords | neutrino | Why |
|---|---|---|---|
| names that are not valid UTF-8 | fold to `""`, all collide | fold byte by byte, each reachable | F15: a defect in warlords |
| two names folding alike | the one the OS lists first (unspecified) | exact case, else first in byte order; a warning | F7 |
| order of listings and matches | hash-map order (unspecified) | sorted | F8 |
| separators in a request | part of the name | a path | F6; warlords never passes one |
| an entry named `DATA\FILE.DAT` | a file of that name | the file `FILE.DAT` in a folder `DATA`, merged with a real `DATA` | F32 |
| `.` and `..` parts; trailing `.`s | part of the name | dropped; a step back; dropped (DOS, Windows) | F32, F37; warlords never passes them |
| a non-ASCII character in a one-character or set part | taken; matches one byte of it | refused, `std::invalid_argument` | F38; warlords' patterns are ASCII |
| `memory_directory::builder::add_file("A")` then `("a")` | the second replaces the first | two files, chosen by the same-name rule | F11: sources keep exact names |
| `memory_directory::builder::add_subdirectory`, `build` | take and give a `shared_ptr<memory_directory>` | take a builder, give a `directory` | F34, F9 |
| OS paths (`path_of_file`, `root_path`) | given | none | F3 |
| callbacks, `shared_ptr` / `unique_ptr` | yes | vectors, value handles | F9, F10 |

warlords' tests pass unchanged in meaning; the cases above get their own tests (§9).

### 6.4 Porting warlords later

When warlords moves to neutrino:

- the ~60 files that use the layer are renamed by §6.1;
- `fgi_directory` becomes an `fgi_source`; `szp_archive::inflate` builds a tree with `directory::make()`;
- the ten OS-path call sites move to streams: the FGI reader (`wl2d_game_assets.cc`), the
  executable parsers (`wl1`, `wl210`), `fs_resource` over `.lbm` / `.pck` (`wl1`, `wl210`), the
  music and sound paths (`audio_registry.cc`), the WL1 map (`wl1_scenario_loader.cc`), the tile
  sheet viewer tool, and the intro sniffer, which also drops its own ASCII-only lookup
  (`intro_variant_sniffer.cc`) for `directory`.

Nothing in this epic changes warlords.

---

## 7. libvfs later

### 7.1 A source over libvfs's client API

libvfs (`~/proj/ares/vfs`) keeps its client API: Unix-style string paths in one mount tree,
`vfs::open_directory`, `vfs::get_stats`, `vfs::open` / `read` / `seek` / `tell` / `close`. It is
case-sensitive and stays so (F4). It becomes one source:

```cpp
class vfs_source final : public neutrino::directory_source {
    public:
        explicit vfs_source(std::string path)   // a libvfs path: "/data/w2"
            : m_path(std::move(path)) {
        }

        std::vector <neutrino::source_entry> list() const override {
            std::vector <neutrino::source_entry> out;
            vfs::directory dir = vfs::open_directory(m_path);
            while (dir.has_next()) {
                auto [name, st] = dir.next();
                if (name == "." || name == "..") continue;
                if (st.type == vfs::stats::eDIRECTORY) out.push_back({name, neutrino::entry_kind::directory, 0});
                else if (st.type == vfs::stats::eFILE) out.push_back({name, neutrino::entry_kind::file, st.size});
            }
            return out;
        }

        std::shared_ptr <const neutrino::directory_source>
        subdirectory(const std::string& name) const override {
            return std::make_shared <vfs_source>(m_path + "/" + name);
        }

        neutrino::file_stream open(const std::string& name) const override {
            // A file_stream over a std::streambuf whose underflow / seekoff / seekpos call
            // vfs::read / seek / tell on the vfs::file*, closed with the stream; built inside
            // neutrino, as the disk source's.
            return vfs_stream(vfs::open(m_path + "/" + name, vfs::READ_ONLY));
        }

        std::string location() const override { return "vfs:" + m_path; }

    private:
        std::string m_path;
};

// Mount with libvfs as it is today; look up with neutrino as everywhere else.
vfs::mount("zipfs", "/home/igor/games/w2.zip", "/data/w2");
const neutrino::directory w2 = neutrino::directory::from(std::make_shared <vfs_source>("/data/w2"));
```

Whether `vfs_source` is public, as written here, or inside neutrino behind a factory, as the disk
and memory sources are (F33), is decided when it is built.

### 7.2 What does not change then

- Game code: a `directory` over libvfs behaves as one over a disk folder (§4).
- libvfs's client API: the source above uses only calls that exist today.
- What libvfs still needs for neutrino is in `assets_design.md` §4.2 and A2–A6 (static build,
  instances, nested archives, thread safety); none of it changes this layer's interface. How
  `eLINK` entries are treated is decided when `vfs_source` is built.

---

## 8. Implementation

### 8.1 Files

| File | Holds |
|---|---|
| `include/neutrino/fs/directory_source.hh` | `entry_kind`, `source_entry`, `directory_source` |
| `include/neutrino/fs/directory.hh` | `directory`, `directory::builder` |
| `include/neutrino/fs/file.hh` | `file` |
| `include/neutrino/fs/file_stream.hh` | `file_stream` |
| `include/neutrino/fs/name_pattern.hh` | `name_match`, `name_pattern`, `name_pattern::builder`, `std::hash<name_match>` |
| `src/neutrino/utils/encoding.hh`, `.cc` | the folding, `utf8_casefold()` (§4.1: utf8proc, the byte-by-byte rule), with `utf8_to_lower()` and `filename_to_lower()`; wide strings to and from UTF-8, `wchar_to_utf8()` and `utf8_to_wchar()`, and paths to and from UTF-8, `path_to_utf8()` and `path_from_utf8()` (a lone surrogate in its three-byte form, F30); internal, in `neutrino::utils` |
| `src/neutrino/fs/folder.hh`, `folder.cc` | the shared state behind handles: one folder's listing, its two indexes, its cached subfolders; internal |
| `src/neutrino/fs/directory.cc`, `file.cc` | the handles, `directory::builder`; path splitting; errors |
| `src/neutrino/fs/file_stream.cc` | the stream |
| `src/neutrino/fs/stream_buffs/bounded_stream_buffer.hh` | the seeking and putting back every buffer shares (F28, §4.7): a class template over the std buffer it extends; internal |
| `src/neutrino/fs/stream_buffs/memory_stream_buffer.hh`, `.cc` | the buffer over shared bytes; internal |
| `src/neutrino/fs/stream_buffs/disk_stream_buffer.hh`, `.cc` | the disk buffer: a `std::filebuf` refusing positions past the end (F28); internal |
| `src/neutrino/fs/directory_sources/disk_source.hh`, `.cc`; `memory_source.hh`, `.cc` | the two sources, in `neutrino::detail`; internal (F33) |
| `src/neutrino/fs/name_pattern.cc` | matching and the builder |
| `include/neutrino/neutrino.hh` | includes the five fs headers |

### 8.2 Internals

- **`folder`** (internal): the source; the folded-name → entries index for files and for
  subfolders, built from one `list()`; a map from a subfolder's exact name to its `folder`, filled
  when first entered; the location. `directory` and `file` hold a `std::shared_ptr<folder>`.
- **The index**: `std::map<std::string, std::vector<source_entry>>` per kind, keyed by folded
  name — sorted for listings, small vectors for the same-name rule; the warning is logged while
  the index is built.
- **Folders the layer makes** (§4.4): a listed name of several parts puts its entry into a
  `folder` with no source of its own, keyed by the folded part; when a real subfolder of that
  folded name is entered, its listing joins the same `folder`. Every entry keeps the source that
  listed it and its whole exact name, which `open()` and `subdirectory()` are called with.
- **`file`**: the `shared_ptr<folder>` and its `source_entry`.
- **`file_stream`**: an `std::istream` whose buffer it owns (`std::unique_ptr<std::streambuf>`),
  and its size. Both buffers derive through `bounded_stream_buffer<Buffer, Derived>`, which seeks
  and puts back the same way for each (a template, since `std::filebuf` already derives from
  `std::streambuf`); each gives it its position, its length and a move. The buffer is a
  `std::filebuf` for a disk file (one that refuses positions past the end, F28), or one over the
  shared bytes that keeps them alive and sets its get area to them (no copy). A move hands the
  buffer over and points the moved-to stream at it (`set_rdbuf`), as `std::ifstream`'s move does;
  the stream moved from is left with no buffer (`rdbuf(nullptr)`, after `exceptions(goodbit)` so
  that its badbit cannot throw out of the `noexcept` move): it is `bad()` and reads and seeks
  nothing.
- **The sources inside neutrino** (F33): `detail::disk_source`, made by `directory::open(root)`,
  and `detail::memory_source`, made by `directory::builder::build()`; each is then listed as
  `directory::from` lists a source. The disk source makes its streams with `from_file`, the memory
  source with `from_bytes` (F35); `file_stream` befriends nothing. `directory::builder` holds each
  file's bytes shared and each subfolder as a builder; `build()` turns them into `memory_source`s.
  A `memory_source` serves a `detail::memory_tree`: its files by exact name, each with its bytes
  shared, and its subfolders, each a `std::shared_ptr<const memory_tree>`; nothing changes a tree a
  source holds, so one subtree can sit in several places.
- **Windows names**: `disk_source` converts with `utils::wchar_to_utf8`, which encodes through
  utf8proc and writes a lone surrogate in its three-byte form (utf8cpp would refuse one).

### 8.3 Dependencies and build

- **utf8proc 2.11.3**: a new `neutrino-cmake/cmake/deps/utf8proc.cmake`,
  `neutrino_fetch_utf8proc()`, `NEUTRINO_UTF8PROC_VERSION`, the shape of `utf8cpp.cmake`;
  fetched with the engine's other private dependencies in `src/neutrino/CMakeLists.txt` and
  linked **privately** into `neutrino_objects` (no public header includes it).
- failsafe (`THROW_RUNTIME`, `LOG_WARN`): already neutrino's;
  sdlpp's `from_istream` when the engine's SDL-based loaders take a `file_stream` (later, F19).
- Shared build: every public type `NEUTRINO_EXPORT`, hidden visibility otherwise.
- The sdlpp seal: the fs headers spell no `sdlpp::`.

---

## 9. Tests

All in `neutrino_tests`, under `test/fs/` (the folding's under `test/utils/`), headless and
hermetic (temporary folders, memory trees; no game data).

| File | What | From |
|---|---|---|
| `test_name_pattern.cc` | every part kind, wildcard stems, extensions, the examples, `<=>`, hash; the `name` field; byte-folded names; non-ASCII characters refused in a one-character or set part | warlords `test_name_template.cc` (23 cases) |
| `test_memory_source.cc` | the source itself: sizes, exact names (case, separators, dots), a file and a folder of one name, shared bytes (no copy), subfolders, one tree in two places, `location()`, names not listed; then, through `directory::make()`: exists / open / subfolders / errors / listings / zero-copy / nested trees; a builder added in two places | warlords `test_memory_directory.cc` (16 cases) |
| `test_disk_source.cc` | the source itself: kinds, sizes, exact names (non-ASCII, not UTF-8, holding `\`, a lone surrogate on Windows), pipes and broken links as files, symbolic links followed, opening, subfolders, `location()`, nothing read before `list()`, its errors, a second `list()`; then, through `directory`: construction, exists, subfolders and their cache, listings, patterns, case-insensitive access on a temporary folder | warlords `test_assets_directory.cc`, its temporary-folder cases (13); the game-data cases (W2, W2SCN, W2D) are not ported: neutrino's tests use no game data, and KE runs on real data |
| `test_directory_rules.cc` | the same-name rule and its warning; byte-order fallback; file and folder of one name; sorted listings; cleaning requests (`/`, `\`, empty parts, `.`, `..`, parts of dots only, final `.`s, a file on the way, climbing above the folder); empty paths; cleaning listed names (a POSIX disk name holding `\`, memory names holding `/`, merged with a real folder of the same folded name, `README.`, a name climbing above its folder left out and warned); byte-folded names on a disk folder (POSIX: a name with the byte `0x81`); handles outliving their parents; listings not refreshed | new |
| `test_file_stream.cc` | read, gcount, seekg, tellg, size, read_all; the end and seeking past it (F28); offsets at the type's limits; move and the stream moved from; parsing through the stream; reading it through `sdlpp::from_istream` — each for a memory and a disk stream; shared bytes; `from_file`'s errors, a non-ASCII name, the size taken at opening; a byte put back only over the same byte, for both | new |
| `test/utils/test_encoding.cc` | full folding, no normalisation, byte-by-byte folding of names that are not UTF-8, a lone surrogate's three-byte form, NUL and the empty name; wide strings to UTF-8 and back, U+FFFD; paths to UTF-8 and back; `filename_to_lower` on POSIX and Windows; with the path cases of the former `test_utf8_path.cc` (a non-ASCII `save_bmp`, narrow literals as UTF-8) | new |

Mutation testing follows the review, as for every step.

---

## 10. Steps

Each step: build, review, fixes, debug `ctest` and mutation testing, then a commit (and a push
when the user says so).

1. **neutrino-cmake**: `utf8proc.cmake` with `neutrino_fetch_utf8proc()`, pinned 2.11.3;
   committed and pushed (the user's libraries rule); pulled into both neutrino build trees.
   *Done when* a neutrino configure fetches it and a test links it. *Done.*
2. **The fs layer**: §3 and §4 in the files of §8.1; the tests of §9. Every detail it needs is
   decided (§2.3). *Done when* the
   ported warlords tests and the new ones pass, debug and release, with no warnings. *Done
   2026-12-24*; F36 and F37 were decided while building it.
3. **KE**: `ke` and `ke_collage` take the data folder and find `ke.rsc` through the layer
   (§5.13); `default_archive` becomes `default_data_folder`. *Done when* KE starts on its data
   folder and the KE tests pass. *Done 2026-12-24*: `ke_tests` also start KE on a copy of
   `ke.rsc` named `KE.RSC`, and on a folder without it, or none, whose message names them.
4. **Docs**: `assets_design.md` records the layer (A1 reversed; AS1 and AS2 reshaped: libvfs
   becomes `vfs_source` later, loader overloads come later) and points here. The website is a
   separate cycle; Trello only when the user asks. *Done 2026-12-24.*

---

## 11. Open questions

None. Q1 was closed on 2026-12-23 by F5's revision; Q2–Q13 were decided the same day as
F21–F32; Q14 (from the review of step 2: with one final `.` dropped, `X..` was listed as `x.`,
which a lookup cleaned to `x`) was decided on 2026-12-24 as F37.
On 2026-12-24 the user asked whether the disk and memory sources should be private to neutrino,
behind factories: decided as F33 and F34; `file_stream::from_file` followed the same day (F35),
and the choices made while building the handles were agreed as F36. A lazy file in a memory tree
(a loader the builder calls at `open()`) was discussed the same day and left out.

---

## References

- warlords: `src/sage/fslayer/` (`vfs_directory.hh`, `assets_directory.*`, `memory_directory.*`,
  `fgi_directory.*`, `szp_archive.*`, `name_template.*`, `utf8_tools.*`), `src/sage/resources/`
  (`loadable_resource.hh`, `fs_resource.*`, `memory_resource.*`), `test/sage/test_*directory.cc`,
  `test_name_template.cc`.
- Shadow of the Comet: `/home/igor/games/shadow_comet/re/docs/` (`containers.md`, `engine.md`,
  `audio.md`, `savegame.md`, `text.md`).
- brix: `src/brix/resources/fs_classic_data_manager.*` (one flat folder, a fixed list of names,
  `SDL_IOStream` for every loader).
- libvfs: `~/proj/ares/vfs/include/vfs/` (`io.hh`, `directory_iterator.hh`, `stats.hh`,
  `system.hh`, `archive.hh`).
- neutrino: [`assets_design.md`](../assets_design.md), `include/neutrino/user_storage.hh`,
  `test/check_sdlpp_seal.cmake`.
- utf8proc: <https://github.com/JuliaStrings/utf8proc>, `utf8proc_map`, `UTF8PROC_CASEFOLD`.
