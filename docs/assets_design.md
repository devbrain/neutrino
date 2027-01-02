# Assets — design draft

Status: **draft, low priority** (written 2026-11-04, facts updated 2026-12-24). Nothing here
is scheduled. The painter ([`render_model.md`](render_model.md)), fonts
([`font_plan.md`](font_plan.md)) and sprites ([`sprite_layer_plan.md`](archive/sprite_layer_plan.md)),
which came first, are built. So is this plan's bottom floor, the file layer for original game
data ([`fs.md`](archive/fs.md), built 2026-12-24): folders looked up as DOS does, streams, name
patterns, sources. This document records the findings so that the rest of the asset layer is
not painted into a corner.

---

## 1. Why

Images, atlases, fonts, sound effects, music and maps are all assets, but neutrino only has
per-type *loaders*, not an asset *system*. Every game has built the missing parts itself:

- **Luxor** — its own `vfs` (`games/luxor/resources/storage/vfs.hh`: directory and archive
  mounts, its own archive formats in `archive.cc`, `set_locale` for localised overlays,
  `read` / `stat` / `list_files`), game detection (`storage/game.cc` recognises "5th
  Passage" by its files), and an `assets` class loading images and sounds through the vfs.
  Data path hard-coded (`luxor.cc:56`).
- **warlords** — its own `vfs_directory`, edition detection with a discover → load-manifest
  step per edition (`wl2`, `wl2deluxe`, `wl2scn`, `wl210`), a `font_service`, a
  `texture_cache`, and a `vault` that stores converted assets (msgpack): a derived-data
  cache.
- **KE** — its data folder from `argv[1]`, or a hard-coded default
  (`krypton_egg::default_data_folder`, and a copy of the path in `ke_collage.cc`), `ke.rsc`
  found in it whatever its case through the file layer
  (`fs.md` §5.13, since 2026-12-24; it was a path read with `std::ifstream`), a hand-made
  `ke_assets` struct owned by the application.

This is the "push common machinery to neutrino" situation again.

## 2. Background

### 2.1 Gregory, *Game Engine Architecture* ch. 7

The runtime resource manager:

- keeps **one copy per resource**, through a **registry** keyed by a unique id — usually a
  path (string or hash); Unreal uses package + in-package path;
- manages **lifetime by scope**: global resources (HUD fonts, the player) live for the
  game; level resources per level, shared ones reference-counted *per level* (increment
  the next level's set, decrement the previous one, load / unload the difference); shorter
  ones (cinematics); music and video **streamed** in chunks;
- **never loads during gameplay unless asynchronously** — either everything up front
  behind a loading screen, or background streaming; synchronous on-demand loads hitch;
- handles **composite resources and referential integrity** (GUID cross-references or
  pointer fix-ups) and **post-load initialisation**;
- organises files as **loose files in development, packed archives** (ZIP / pak) for
  shipping: faster, compressed, modular — e.g. one archive per language;
- has an offline side: a resource database (metadata on *how* to build each asset) and an
  asset conditioning pipeline (export → compile → link) with dependency rules.

### 2.2 Current practice

| Engine / library | What is relevant |
|---|---|
| Godot | `res://` virtual paths and `uid://` ids that survive moves; typed loaders per format; path-keyed cache; import step (source + `.import` metadata → engine format); **PCK packs mounted as overlays** (patches, mods, DLC); threaded loading with progress |
| Bevy | `AssetServer`, typed refcounted `Handle<T>`; a loader per extension; async loading and load events; hot reload; asset sources (file, embedded, http); processed assets with meta files |
| Unity Addressables | assets addressed by key, grouped into bundles; async load handles with explicit release |
| PhysicsFS / LÖVE | mount directories and archives with precedence, a separate write directory, typed loaders on top |
| SDL3 | `SDL_IOStream` as the universal byte source; `SDL_Storage` (read-only *title* storage vs *user* storage, built for consoles); `SDL_AsyncIO` with completion queues; `SDL_GetBasePath` / `SDL_GetPrefPath`. lib_sdlpp wraps all of them (`sdlpp/io/iostream.hh`, `storage.hh`, `async_io.hh`, `filesystem.hh`) |

## 3. Neutrino today

| Asset | Loader input | Cache / identity | Lifetime |
|---|---|---|---|
| image | `load_image(path)`, `load_image(span)`, `decode_image(span, decoder)` | — | caller |
| atlas | `atlas::create(build_atlas(bank))`, `load_picture(path)` → an `atlas` (R62, 2026-12-17; `register_atlas` is internal) | atlas id (registry) | RAII object (move-only, as a font) |
| tileset (world) | TMX loader, filesystem paths | `resource_cache`: content-keyed, acquire / release, cold LRU budget; whether it stays is RM11's | refcount + budget |
| sound effect | `load_sfx(std::string)`, `load_sfx(std::istream&)` | — | RAII object |
| music | `load_music(std::string)`, `load_music(std::istream&)`, `play_music(path)` | — | RAII object, streamed |
| font | `font::create(bytes [, decoder], face, font_options)`, `font::create(bios_font)`, `font::create(glyph_atlas&&, glyph_mapping)`; `font::at_size` (`font_plan.md` P12) | a `font` object, registered in the application's font registry, giving the `font_id` the drawing calls take; no content key; the sizes of a scalable face share it | RAII object (move-only, as a texture); a scalable face is freed with its last size |

Four input types (`std::string`, `std::filesystem::path`, `std::span<const uint8_t>`,
`std::istream&`) across loaders; path overloads go straight to the OS file system. Decoder
registration exists per type (`register_image_decoder`, the audio `register_decoder`, the
planned `register_font_decoder`) but is not unified.

The file layer (`fs.md`, 2026-12-24) is in front of the loaders, not yet inside them: a game finds
a file with `directory` (`directory::open(root)`, a memory tree from `directory::make()`, or a
`directory_source` of its own) and reads it as a `file_stream`, which is an `std::istream`, so
`load_sfx` and `load_music` take one already, and `read_all()` gives the bytes the span
loaders take. Overloads taking a `file` or a `file_stream` come later (`fs.md` §1.3).

## 4. libvfs (`~/proj/ares/vfs`)

The author's own VFS library; already on neutrino-cmake (commit `b9d7f4b`).

### 4.1 What it provides

- **A Unix-style mount tree**: `vfs::mount(fstype, args, mount_point)`, a global `fstab`,
  `open_directory`, `get_stats` (size, type, attributes), a global cwd.
- **File I/O**: `open` / `read` / `write` / `seek` / `tell` / `truncate` / `unlink` /
  `create_directory`, read-only and creation modes; `std::istream` / `std::ostream`
  adaptors (`file_input_stream`, `file_output_stream`).
- **Filesystem modules**: `physfs` (a real directory), `zipfs` (miniz), `tarfs`, `lhafs`
  (lhasa), `floppyfs` (FAT disk images); also `7zipfs`, `rarfs`, `olefs` (`iso9660` is a
  README only). LHA and floppy images fit DOS / Amiga data.
- **Extension**: a C plugin ABI (`include/vfs/api/vfs_module.h`, shared libraries loaded
  with `load_module(path)`) and in-process registration
  (`load_module(std::unique_ptr<module::filesystem>)`); `extra_tools/archived_fs.hh` and
  `read_only_fs.hh` turn "a list of entries + a reader" into a read-only filesystem —
  where Luxor's, KE's and warlords's archive formats would go.
- **`vfs::archive`**: use an archive without mounting it.
- **Tests**: mount, open, read / write, streams, unlink.

### 4.2 Fit against neutrino's needs

| Need | libvfs |
|---|---|
| mount directories and archives under virtual paths | ✅ |
| pluggable archive formats, including game formats | ✅ modules + `archived_fs` helpers |
| stream access for existing loaders and parsers | ✅ `file_input_stream` |
| write location for saves | ✅ a writable `physfs` mount (e.g. the pref path at `/save`) |
| **overlays** (patch / mod / locale over base data) | ❌ one filesystem per mount point; mounting the same path twice throws "this path is already mounted" (`fstab::mount`) |
| **case-insensitive lookup** (DOS data on Linux) | ❌ not handled in path resolution |
| **thread safety** (decoding on workers) | ❌ global tables, no locking |
| `SDL_IOStream` bridge (SDL_image, onyx, musac `io_stream`) | ❌ only `std::iostream` |
| RAII file handles | ❌ raw `vfs::file*` + `close()` |
| archives that are themselves VFS files (nested, in memory) | ❓ archive modules receive a `params` string (`zipfs::create_archive_io(params)`) and appear to open OS paths — to be confirmed |
| static builds and web | ⚠️ shared library by default (`NEUTRINO_VFS_BUILD_SHARED ON`) with DLL plugin loading; Emscripten needs a static build with in-process modules only |
| instances vs a global | ⚠️ one process-wide VFS: fine for a game, awkward for test isolation and tools that open several data sets (warlords editions) |
| dependencies | ⚠️ `bsw` (string tokenizer, buffered stream buffers) and `failsafe`; neutrino does not use bsw today |

## 5. Proposed architecture

The same arrangement as onyx_image and onyx_font: libvfs underneath, neutrino's own
vocabulary on top. Games mount data and open files through neutrino types only.

*Reshaped 2026-12-22 by the file layer (`fs.md`):* lookup in any case, paths, sorted listings,
patterns and the stream are neutrino's, above every source (`fs.md` F4, F11); libvfs comes in
under that layer as one more source, `vfs_source` (`fs.md` §7), not under a facade that asks it
for case-insensitive mounts. The middle column below is that layer, with the mounts with precedence
it does not have yet (overlays, `fs.md` F19).

```
 game                    asset groups, typed loads, its own data layout
 ─────────────────────────────────────────────────────────────────────────────
 neutrino (public)       data locator   │ file layer (fs.md)      │ typed loaders + caches
                         base / pref    │ directory, file,        │ load<T>(vpath) → image,
                         path, original │ file_stream; any case,  │ image_bank, atlas, font,
                         game detection │ patterns; later: mounts │ sound, music, map, bytes;
                                        │ with precedence         │ caches; groups; async
 ─────────────────────────────────────────────────────────────────────────────
 sources                 the disk, memory trees, the games' own (FGI); libvfs later as
                         vfs_source: mount tree, modules (physfs, zip, tar, lha, floppy)
```

### 5.1 Byte source

*Built 2026-12-24 as `file_stream` (`fs.md` F5, F21):* one move-only stream type for every
source, and it is an `std::istream`, with `size()` and `read_all()` → bytes. The SDL-based
loaders will read it through `sdlpp::from_istream` inside the engine (`fs.md` F19), so the fs
headers spell no SDL type; audio takes an `std::istream` already. Still to come: every loader
taking it, and path overloads that go *through* the layer (AS2).

(The draft had an `SDL_IOStream`-backed stream opened from the VFS, plus `read_all(vpath)`.)

### 5.2 VFS facade

- `mount(vpath, source, options)` with **precedence** (overlays for patches, mods and
  locale, as Luxor's `set_locale` does today). *Case-insensitive lookup is not a mount option
  any more:* the file layer does it above every source, always (`fs.md` F4, §4).
- RAII file handles, `exists`, `stat`, `list`: *built 2026-12-24* as value handles,
  `directory` (`exists`, `subdirectory`, `file`, `files`, `subdirectories`, `match`) and `file`
  (`open`, `name`, `size`), `fs.md` §3.
- A writable mount for saves at the pref path, separate from read-only game data (SDL's
  title / user storage split). *The saves half exists since 2026-12-20:* `user_storage.hh`,
  SDL user storage held by the engine from `ready()` to quit and named by
  `application_config::organization` and `application_name` (decided with the user: storage,
  not a raw pref path; free functions; poll `user_storage_ready()`; nullopt / false and a log
  line on failure; `commit_user_storage()`). The VFS can mount it when it comes. The two
  names name the save folder, so the application checks they hold only ASCII letters, digits,
  spaces, '-' and '_', with no space at either end and no name Windows reserves (the user,
  2026-12-20, after the review found ':' refused on Windows alone). Paths are
  `std::filesystem::path`, and narrow strings are UTF-8 in them: `path("сохранение.sav")`
  and a path from UTF-8 text name the right file. On Windows with MSVC or clang-cl,
  neutrino's CMake gives every executable that links neutrino directly or through PUBLIC
  links `/utf-8` (MSVC) and a UTF-8 code-page manifest (Windows 10 version 1903 or later),
  hidden from the game; MinGW, older Windows and a PRIVATE-only link keep the ANSI code page (the user,
  2026-12-22, replacing the 2026-12-20 rule that UTF-8 text became a path through utf8cpp,
  `path(utf8::utf8to16(text))`). The engine's own conversions stay explicit
  (`utils/encoding.hh`).

### 5.3 Data locator

Base path, pref path, and a standard way to locate *original game data*: configuration or
command line first, then probing known install layouts. Edition / version detection
belongs to the same step (Luxor's `storage/game.cc`, warlords's discover per edition) —
neutrino provides the probing machinery, the game provides the signatures.

### 5.4 Typed loaders, identity and caching

- `load<T>(vpath)` over the existing decoders; one registration scheme for image,
  image bank, font, audio and map decoders.
- **One copy per key**: a generic cache keyed by virtual path or by the game's name
  (the 2026-11 sprite plan's `atlas_cache`, never built, was one). `resource_cache` (tilesets)
  shows the acquire / release / budget shape already in the tree.
- Identity stays id-based where it already is (atlas ids never reused, value handles):
  that gives referential integrity without fix-up tables.

### 5.5 Lifetime: scopes and groups

Gregory's global / level / cinematic / streamed split matches what is already decided: an
atlas lives as long as its owner (R62), *group release* later (`render_model.md` §8.2).
An **asset group** — a manifest of what a level or scene needs — is the natural unit for
that release and gives a loading screen something to count.

### 5.6 Background loading

Synchronous on the main thread today. Minimum: "load this group with progress behind a
loading scene" — file reads through `SDL_AsyncIO` or worker threads, decoding on workers,
GPU upload on the main thread. Requires a thread-safe VFS (§4.2). Separate "load" and
"upload" lifecycle hooks were looked at on 2026-12-20 and left alone by the user: the
resource types upload themselves (`atlas::create`, `font::create`), so background loading
comes as this API (AS6), not as hooks.

### 5.7 Development conveniences

- **Hot reload**: file watching + replacement in place (`render_model.md` §8.2).
- **Diagnostics**: loaded assets and sizes; missing assets reported with the virtual path
  and the mount list; load timings.
- **Derived-data cache** (optional): converted results of expensive original-format
  conversions, keyed by source hash + converter version — the runtime form of Gregory's
  conditioning pipeline, as warlords's `vault` does. neutrino-native games could pack
  offline instead (atlases, baked fonts).

### 5.8 Not needed

A resource database with revision history, chunk / stack allocators, pointer fix-up tables
(Gregory himself: choose from measured need).

## 6. Open decisions

- **A1 — overlays and case-insensitive lookup: in libvfs or in the facade?** Proposed: in
  libvfs — they are filesystem semantics, and the facade would otherwise re-resolve paths.
  *Case-insensitive lookup decided the other way on 2026-12-22 (`fs.md` F4):* it sits above
  libvfs, in neutrino's file layer, which resolves every path itself (`fs.md` §4.4), and libvfs
  becomes a source built from its existing client calls. Overlays stay open, for the mounts
  (not in the file layer's epic, `fs.md` F19).
- **A2 — libvfs build profile for neutrino.** Proposed: static, in-process modules only;
  the shared-library plugin path stays in libvfs for other users.
- **A3 — nested archives.** Can archive modules read from a stream / VFS file instead of
  an OS path? Needed for archives inside game archives and for in-memory data.
- **A4 — one global VFS or instances.** The engine needs one; tests and multi-edition
  tools want instances. Proposed: instances in libvfs, one engine-owned instance in
  neutrino.
- **A5 — `bsw` dependency.** Keep, or replace the few uses (tokenizer, stream buffers)
  so neutrino does not pull another library.
- **A6 — key type.** Virtual path strings, hashed paths, or game-chosen names; the cache
  needs one answer (Godot-style uids that survive moves are not needed for original-data
  games).

## 7. Milestones (unscheduled)

- **AS1 — libvfs fixes**: union mounts with precedence, locking, stream-input archive
  modules (A3), static profile (A2), instances (A4). *Reshaped 2026-12-22:* no
  case-insensitive mounts (the file layer folds, A1); needed only once libvfs comes in as
  `vfs_source` (`fs.md` §7).
- **AS2 — neutrino VFS facade + byte source**: mounts, RAII files, `read_all`,
  `open_io` → `SDL_IOStream`; every loader accepts it; path overloads route through the
  VFS. *Reshaped and half built 2026-12-24:* the file layer (`fs.md`) is the handles and the
  byte source (`directory`, `file`, `file_stream`, an `std::istream`, no `SDL_IOStream` in the
  public API); libvfs joins it later as `vfs_source`. Still to do: the loader overloads taking a
  `file` or a `file_stream`, path overloads routed through the layer, and mounts with
  precedence.
- **AS3 — data locator**: base / pref path, original-data discovery and edition probing;
  KE and Luxor drop their hard-coded paths.
- **AS4 — game archives as modules**: Luxor's archives, KE's `.rsc`; Luxor's own `vfs`
  retires. *Reshaped 2026-12-22 (`fs.md` F17):* a game's archive format stays in the game, as a
  `directory_source` of its own when its files are opened by name through the layer (warlords'
  FGI, `fgi_source`), or parsed from a `file_stream` by the game's own reader (KE's `.rsc`, as
  KE does since 2026-12-24; Shadow's index-addressed PAK, `fs.md` §5.10).
- **AS5 — typed loaders and caches**: `load<T>`, unified decoder registration, one cache
  shape for every asset type.
- **AS6 — asset groups and background loading**: manifests, group release
  (`render_model.md` §8.2), progress for a loading scene.
- **Later**: hot reload, diagnostics, derived-data cache.

Dependencies: AS1 → AS2 → AS3, AS4, AS5 → AS6. AS2 is the step that pays off first: once
every loader takes one byte source, fonts, audio and images can be loaded from archives
without game code. Since 2026-12-24 AS2's first half, the file layer, is built without AS1;
AS1 waits for `vfs_source`.

## 8. Relation to the other plans

- **The file layer** ([`fs.md`](archive/fs.md), built 2026-12-24): the bottom floor of this plan —
  folders of original data looked up as DOS does, `file_stream`, name patterns, and sources
  (the disk, memory trees, the games' own, libvfs later). Typed loaders, caches, groups and
  background loading build on it; background loading (AS6) decides what threads it needs
  (`fs.md` §4.8).

- **Sprites** (R62, RM2, built 2026-12-19): an atlas is an owner, as a font is; a cache of
  atlases (§5.4) and reload (replacement in place) are not built.
- **Painter** (§8): replacement in place, group release, device reset — the GPU side of
  lifetime; asset groups (§5.5) decide *when* a group is released.
- **Fonts** (FM4): `font::create(bytes, …)` takes the byte source of §5.1 once it exists;
  glyph-bank decoders are typed loaders (§5.4).
- **Audio**: `load_sfx` / `load_music` gain the byte-source overload; music keeps
  streaming.

## References

- J. Gregory, *Game Engine Architecture*, 3rd ed., ch. 7: §7.1 file system, §7.2.1
  offline resource management, §7.2.2 runtime resource management (registry, lifetime,
  memory, composite resources, cross-references, post-load initialisation).
- neutrino: [`fs.md`](archive/fs.md), the file layer's guide.
- libvfs: `~/proj/ares/vfs` (`include/vfs/*.hh`, `include/vfs/api/vfs_module.h`,
  `src/extra/*`).
- SDL3: `SDL_iostream.h`, `SDL_storage.h`, `SDL_asyncio.h`, `SDL_filesystem.h`.
