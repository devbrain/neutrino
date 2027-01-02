---
sidebar_position: 2
title: Building Neutrino
description: Clone, configure, build, and run one of the examples.
---

# Building Neutrino

Neutrino builds with CMake and fetches every library it uses itself. There is no vendored
submodule to initialise — configuring the project downloads what it needs. The one thing it
cannot fetch is the operating system's own part: on Linux, SDL3 needs the development files of
the window system, and of the sound system for sound.

## Requirements

| | |
|---|---|
| **CMake** | 3.20 or newer |
| **Compiler** | Anything with solid C++20 support. The standard is set to 20 and required, so a compiler that cannot provide it fails at configure time rather than midway through the build |
| **Git** | Used by CMake to fetch dependencies |
| **Network** | Required at configure time, for the same reason |
| **Linux only** | The development packages of X11 or Wayland (both is better), and of ALSA, PulseAudio or PipeWire |

On Linux, SDL3's configure looks for the window system's development files and stops with an
error when it finds neither X11's nor Wayland's. The sound backends are looked for the same way;
a build without any of them has no sound. SDL lists the packages in its `docs/README-linux.md`
(after the first configure, at `build/_deps/sdl3-src/docs/README-linux.md`); on Ubuntu 22.04 and
later the set it names, less `gnome-desktop-testing` for SDL's own tests, is

```bash
sudo apt-get install build-essential git make pkg-config cmake ninja-build \
  libasound2-dev libpulse-dev libaudio-dev libfribidi-dev libjack-dev libsndio-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev \
  libxtst-dev libxkbcommon-dev libdrm-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev \
  libegl1-mesa-dev libdbus-1-dev libibus-1.0-dev libudev-dev libthai-dev libusb-1.0-0-dev \
  libpipewire-0.3-dev libwayland-dev libdecor-0-dev liburing-dev
```

The instructions below were verified from a clean clone on Ubuntu 24.04 with GCC 13.3 and
CMake 3.28.

## Clone, configure, build

```bash
git clone https://github.com/devbrain/neutrino.git
cd neutrino
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

The configure step is the slow one — it clones and configures every dependency, which took about
two minutes on a warm network. Subsequent configures reuse what it fetched.

:::note[What gets downloaded]

Configuring pulls in [neutrino-cmake](https://github.com/devbrain/neutrino-cmake) (the shared build
infrastructure), then SDL3 and sdlpp, euler, bstream, the onyx image/font/animation libraries,
musac for audio, lib_nuklearpp for the UI, stb, pugixml, nlohmann/json, utf8proc, zstd and
doctest, and what those need in turn. The games under `games/` add their own: Luxor fetches
sinfl, 7-Zip and tinyobjloader, and builds the re2c and Lemon grammar tools. Everything lands
under `build/_deps/`. Nothing is installed system-wide.
:::

## Run something

Every program lands in `build/bin/`, and each finds its files wherever it is started from.

```bash
./build/bin/neutrino_sprite_demo   # a sprite sheet: pictures, sprites and their instances
./build/bin/neutrino_map_viewer    # Tiled maps: orthogonal, isometric, hexagonal
./build/bin/neutrino_render_demo   # a turning picture lit by a torch that follows the mouse
./build/bin/neutrino_tutorials     # the drawing tutorial's parts, all but 2 and 3
./build/bin/neutrino_howto         # the How-to pages' recipes
./build/bin/simplex_starfield      # the Simplex tutorial's starfield
./build/bin/simplex_intro          # the Simplex tutorial's oldschool intro
./build/bin/neutrino_demo_demoscene   # a gallery of 1990s demoscene effects
```

The platformer tutorial's steps are `neutrino_tutorial_01_window_and_scene`,
`neutrino_tutorial_02_one_sprite` and `neutrino_tutorial_03_keyboard_movement`, and the drawing
tutorial's parts 2 and 3 are `neutrino_tutorial_drawing_02_order` and
`neutrino_tutorial_drawing_03_camera`; the [tutorials](../tutorial/index.md) say what each
shows, and the [How-to](../howto/index.md) how its launcher numbers the recipes.

The test suites are a good second check that the build is sound. `ctest` runs them all (the
demoscene gallery's suite takes several minutes in a Debug build); the engine's own is
`neutrino_tests`:

```bash
ctest --test-dir build
./build/bin/neutrino_tests
```

:::caution[The games need data they do not ship]

The ports under `games/` build too, but they read the data files of the original DOS and Windows
games, which are not in the repository. `ke` (Krypton Egg) takes the folder that holds `ke.rsc`:
`./build/bin/ke <data folder>`; without it, it tries a default folder and stops with an error
naming the folder when `ke.rsc` is not there. `luxor` reads its game's data from a folder set in
its source, `games/luxor/luxor.cc`. `it_res_parser` lists the resources of IT's `IT.EXE`, the file
named as its argument. Use the examples and the tutorials instead.
:::

## Build options

Every option is prefixed `NEUTRINO_NEUTRINO_` — the component name appears twice because the
shared build infrastructure namespaces options per component, and this component is itself called
`neutrino`.

| Option | Default | Effect |
|---|---|---|
| `NEUTRINO_NEUTRINO_BUILD_TESTS` | `ON` when top-level | Builds `neutrino_tests` |
| `NEUTRINO_NEUTRINO_BUILD_EXAMPLES` | `ON` when top-level | Builds the example programs |
| `NEUTRINO_NEUTRINO_BUILD_TUTORIALS` | `ON` when top-level | Builds the [tutorial](../tutorial/index.md) programs |
| `NEUTRINO_NEUTRINO_BUILD_GAMES` | `ON` when top-level | Builds IT, KE and Luxor, including their tools and tests |
| `NEUTRINO_NEUTRINO_BUILD_DEMOSCENE` | `ON` when top-level | Builds the demoscene gallery (requires the UI) |
| `NEUTRINO_NEUTRINO_ENABLE_UI` | `ON` | Builds the [UI](../concepts/ui.md) (lib_nuklearpp); the tutorials' launchers (the drawing parts and the How-to recipes) and the demoscene gallery need it |
| `NEUTRINO_NEUTRINO_BUILD_DOCS` | `OFF` | Adds the `neutrino_api_docs` target, the Doxygen API reference (needs Doxygen) |
| `NEUTRINO_NEUTRINO_BUILD_SHARED` | `OFF`, or `BUILD_SHARED_LIBS` when that is set | Shared instead of static library |
| `NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD` | `ON` | zstd-compressed TMX layer data |

The shared build infrastructure defines two more options for every component,
`NEUTRINO_NEUTRINO_BUILD_BENCHMARKS` and `NEUTRINO_NEUTRINO_INSTALL`. Neutrino has no benchmarks
and no install rules, so neither changes anything.

Tests, examples, tutorials, games and the demoscene gallery default to `ON` in a native
standalone build. When you cross-compile or add Neutrino to another project, all five
options stay `OFF` even if the parent sets them to `ON`.

For a faster build, turn off what you are not using:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DNEUTRINO_NEUTRINO_BUILD_TESTS=OFF \
  -DNEUTRINO_NEUTRINO_BUILD_EXAMPLES=OFF \
  -DNEUTRINO_NEUTRINO_BUILD_TUTORIALS=OFF \
  -DNEUTRINO_NEUTRINO_BUILD_GAMES=OFF \
  -DNEUTRINO_NEUTRINO_BUILD_DEMOSCENE=OFF
```

### The API reference

The [API reference](pathname:///api/) is made by Doxygen from the headers' comments:

```bash
cmake -S . -B build -DNEUTRINO_NEUTRINO_BUILD_DOCS=ON
cmake --build build --target neutrino_api_docs
```

The pages land in `build/docs/api/html/`; open `index.html` there. The site's footer links them
at `/api/`, so publishing the site takes a copy of them at its `api/` folder, as
`website/build/api/` after `npm run build`: the site's build does not make them.

## Using Neutrino in your own project

If your project already includes `NeutrinoInit` from
[neutrino-cmake](https://github.com/devbrain/neutrino-cmake), use the engine recipe.

```cmake
include("${NEUTRINO_CMAKE_DIR}/deps/neutrino.cmake")
neutrino_fetch_neutrino()

add_executable(my_game main.cc)
target_link_libraries(my_game PRIVATE neutrino::neutrino)
```

For a local checkout, pass `-DFETCHCONTENT_SOURCE_DIR_NEUTRINO=/absolute/path/to/neutrino`
when configuring. You can also replace the first two lines with `add_subdirectory(neutrino)`
if the engine is in a `neutrino/` folder under your project.

Linking the target brings its include directories and its C++20 requirement with it — you do not
need to set the standard or spell out include paths yourself.

### Embedding files in the program

`neutrino_embed_files()` turns files into C++ arrays compiled into a target, so a game can carry
small assets (a font, a logo, a shader) without reading them from disk. It is defined once
Neutrino has been added:

```cmake
neutrino_embed_files(my_game
    NAMESPACE my_game::assets
    FILES assets/logo.png assets/click.wav)
```

Each file becomes a header named after it (`logo.png` gives `logo_png.hh`), made at build time
and remade when the file changes:

```cpp
#include "logo_png.hh"

std::span<const std::uint8_t> bytes = my_game::assets::logo_png_data();
static_assert(my_game::assets::logo_png.size() > 0);   // a constexpr std::array
```

`FILES` are relative to the calling `CMakeLists.txt`. `SYMBOL` names a single file's array
instead of its file name, and `OUTPUT_DIR` moves the generated headers. Two files that would
get the same name are an error at configure time.

The headers are made by `bin2c`, a small tool that runs on the build machine. When you
cross-compile — for WebAssembly with Emscripten, or for Android or iOS — it is compiled with the
host's C++ compiler while CMake configures, so the same call works there unchanged.

## Next

With a build in hand, the [concepts](../concepts/index.md) explain the model behind the engine —
start with [The frame](../concepts/the-frame.md). The [tutorials](../tutorial/index.md) build a
small platformer from an empty window up, and walk through the drawing API part by part.
