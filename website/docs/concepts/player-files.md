---
sidebar_position: 7
title: The player's files
description: Settings, saves and high scores in the place each platform keeps for them, named by the game's organization and name.
---

# The player's files

A game keeps the player's settings, saves and high scores in its **user storage**: the place the
platform keeps for that game and that player. On a desktop it is a folder under the user's
profile; on a console, the save-data device. The calls are free functions in
`<neutrino/user_storage.hh>`, which comes with `<neutrino/neutrino.hh>`.

## Naming the storage

Two fields of `application_config` name it: who makes the game, and the game.

```cpp
neutrino::application_config cfg;
cfg.title = "Sky Duel";
cfg.organization = "Example Games";
cfg.application_name = "Sky Duel";
```

Set both or neither: one without the other is refused when the application is made. Without
them the game has no user storage, and the calls below fail.

As they name a folder, each may hold only ASCII letters, digits, spaces, `-` and `_`, may not
start or end with a space, and may not be a name Windows reserves (`CON`, `NUL`, `COM1`, ...).
The application refuses any other when it is made, on every platform, so a name that only
Windows would refuse is caught on the machine the game is written on. Never change them once
the game is out: the player's saves stay in the folder the old names gave. On Linux the folder is
`~/.local/share/Example Games/Sky Duel/`; on Windows it is under `%APPDATA%`. The two names are
also told to the system as the application's creator and name, which, for one, is what the
desktop's audio mixer shows for the game.

## When the calls work

The engine opens the storage just before `ready()` and closes it just after `teardown()`, so
`ready()` can read the settings and `teardown()` can save them. In between it may not be ready
at once: on some platforms the system first asks which player is playing. A game polls
`user_storage_ready()`, and reads and writes once it is true; the frame loop runs meanwhile. On a
desktop it is ready from the start.

Every call needs the running application and the two names; reads and writes also need the
storage ready. These are the game's errors and throw. Like the rest of the engine, the calls are
made on the main thread.

## Reading and writing

```cpp
#include <neutrino/user_storage.hh>

void load_settings() {
    if (const auto text = neutrino::read_user_text("settings.ini")) {
        parse_settings(*text);
    }   // nullopt: the first run, no settings yet
}

void save_game(int slot, std::span<const std::uint8_t> bytes) {
    const std::filesystem::path file = std::filesystem::path("saves") / ("slot" + std::to_string(slot) + ".sav");
    if (!neutrino::write_user_file(file, bytes)) {
        show_message("The game could not be saved");
    }
}
```

| Call | Does |
|---|---|
| `read_user_file(path)`, `read_user_text(path)` | The file's bytes, or its text; `nullopt` when there is none |
| `write_user_file(path, bytes)`, `write_user_text(path, text)` | Writes the file, replacing it; makes the folders on the way |
| `user_file_exists(path)` | Is there a file or folder there? |
| `list_user_files(folder)` | The names in a folder, the storage's top by default |
| `remove_user_file(path)` | Removes a file, or an empty folder |
| `rename_user_file(from, to)` | Renames or moves; makes the folders on the way to `to` |
| `commit_user_storage()` | Makes the platform keep what was written (below) |

Paths are relative to the storage and may run through folders (`saves/slot1.sav`), with `/`
between the parts on every platform. They may not be absolute or hold `.` or `..`, and outside
Windows, where it separates the parts, a name may not hold `\`. Names may be any Unicode: they
reach the platform as UTF-8.

The engine's text is UTF-8, and a `std::string` holding it needs a word when it becomes a path:
on Windows a path made from a plain `std::string` reads it in the system's code page, and a
name outside that page comes out wrong. A literal is written as a `u8` string; text the game
holds goes through UTF-16 with utf8cpp, which comes with the engine (through failsafe). (MSVC
reads a source file without a BOM in the system's code page unless given `/utf-8`, so there a
non-ASCII literal needs a BOM in its file, or `\u` escapes: `u8"\u0441\u043E..."`.)

```cpp
#include <utf8.h>

// A literal
const std::filesystem::path slot(u8"сохранение.sav");
// Text the player typed (UTF-8); text that is not UTF-8 throws utf8::invalid_utf8
const std::filesystem::path named(utf8::utf8to16(typed_name) + u".sav");
// A listed name back as UTF-8 text
for (const std::filesystem::path& p : neutrino::list_user_files("saves")) {
    show(utf8::utf16to8(p.u16string()));
}
```

A missing file is the normal first-run case: the reads give `nullopt` and say nothing, and
removing it is done already. Any other failure — a full disk, a name the platform refuses, a
folder where a file was meant — is logged, and the call reports it: `nullopt`, `false`, or an
empty list. The game decides what the player sees; nothing ends it.

## Committing

Some platforms keep writes only when the storage is closed. `commit_user_storage()` closes it and
opens it again, so after a save a crash later loses nothing; the engine also closes it when the
game quits. `user_storage_ready()` may be false for a moment after a commit, where opening takes
time. On a desktop each write is on disk at once anyway.

On the web the files outlive the page only when SDL is built with
`SDL_EMSCRIPTEN_PERSISTENT_PATH`, which keeps them in the browser's storage; without it they
live in memory and go with the tab.

## Next

- [The window and the mouse pointer](./window-and-pointer.md) — the other things a running game
  changes about its place on the desktop.
