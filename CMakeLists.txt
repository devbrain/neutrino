cmake_minimum_required(VERSION 3.20)

project(neutrino
    VERSION 0.1.0
    LANGUAGES CXX C
)

# ============================================================================
# Neutrino CMake Integration
# ============================================================================

include(FetchContent)
include(GenerateExportHeader)

if(NOT DEFINED NEUTRINO_CMAKE_DIR)
    FetchContent_Declare(neutrino_cmake
        GIT_REPOSITORY https://github.com/devbrain/neutrino-cmake.git
        GIT_TAG master
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(neutrino_cmake)
    set(NEUTRINO_CMAKE_DIR "${neutrino_cmake_SOURCE_DIR}/cmake")
endif()

list(APPEND CMAKE_MODULE_PATH "${NEUTRINO_CMAKE_DIR}" "${CMAKE_SOURCE_DIR}/cmake")
include(NeutrinoInit)

# ============================================================================
# Options
# ============================================================================

neutrino_define_library_options(neutrino)
option(
    NEUTRINO_NEUTRINO_BUILD_TUTORIALS
    "Build tutorial programs"
    ON)
neutrino_option(
    NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD
    "Enable zstd-compressed TMX data support"
    ON)
# The UI (render_model.md R59): lib_nuklearpp's core and toolkit on a scene's layers, its input
# routed by the scene manager. OFF, <neutrino/ui/...>, declare_ui() and ui() are absent;
# base_scene keeps the same layout either way.
neutrino_option(
    NEUTRINO_NEUTRINO_ENABLE_UI
    "Build the UI subsystem (lib_nuklearpp)"
    ON)

# ============================================================================
# IDE folders
# ============================================================================
# Targets are grouped by kind in IDEs (CLion's run configurations, Visual Studio, Xcode):
# each subdirectory names its folder; dependencies without a folder of their own land
# in Dependencies.

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set(CMAKE_FOLDER "Dependencies")

# ============================================================================
# Dependency tests
# ============================================================================
# neutrino builds its own tests (NEUTRINO_NEUTRINO_BUILD_TESTS), never a dependency's.
# BUILD_TESTING is CTest's switch for a project's test tree; OFF, a dependency that calls
# include(CTest) (pugixml) enables no tests and adds no CTest dashboard targets
# (Nightly*, Experimental*, Continuous*).

set(BUILD_TESTING OFF)

# ============================================================================
# Shared build
# ============================================================================
# neutrino's public API exposes SDL (image = sdlpp::surface), sdlpp, musac, onyx_image and
# onyx_font. Static copies of them inside libneutrino.so would sit next to the program's own
# copies (two SDLs, two sets of global state), so in a shared build they are shared too.
# Private dependencies (pugixml, zstd) stay static: built position-independent, linked into
# the .so and hidden there (see --exclude-libs in src/neutrino/CMakeLists.txt).
if(NEUTRINO_NEUTRINO_BUILD_SHARED)
    foreach(_dep SDLPP MUSAC ONYX_IMAGE ONYX_FONT NUKLEARPP)
        set(NEUTRINO_${_dep}_BUILD_SHARED ON CACHE BOOL "" FORCE)
    endforeach()
    unset(_dep)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    # sdlpp fetches SDL3 static; fetch it shared first, so sdlpp and musac find this one.
    include(${NEUTRINO_CMAKE_DIR}/deps/SDL3.cmake)
    neutrino_fetch_SDL3(SHARED)
endif()

include(${NEUTRINO_CMAKE_DIR}/deps/sdlpp.cmake)
neutrino_fetch_sdlpp()

include(${NEUTRINO_CMAKE_DIR}/deps/euler.cmake)
neutrino_fetch_euler()

# Binary I/O shared by the engine and game resource parsers.
if(NOT TARGET neutrino::bstream)
    FetchContent_Declare(bstream
        GIT_REPOSITORY https://github.com/devbrain/lib_bstream.git
        GIT_TAG e741fca8c703b48e95fbfc51674857e2fdd227c1
    )
    FetchContent_MakeAvailable(bstream)
endif()

# stb single-header libraries. Declared BEFORE onyx_image (which also pulls stb):
# FetchContent honours the first declaration, so pinning to a fixed commit here
# makes the stb version reproducible for both neutrino and onyx_image instead of
# tracking a moving master. neutrino itself no longer uses stb (atlases are packed by
# its own shelf packer).
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 31c1ad37456438565541f4919958214b6e762fb4
    DOWNLOAD_ONLY YES
)
FetchContent_MakeAvailable(stb)

include(${NEUTRINO_CMAKE_DIR}/deps/onyx_image.cmake)
neutrino_fetch_onyx_image()
include(${NEUTRINO_CMAKE_DIR}/deps/onyx_font.cmake)
neutrino_fetch_onyx_font()

include(${NEUTRINO_CMAKE_DIR}/deps/onyx_anim.cmake)
neutrino_fetch_onyx_anim()

include(${NEUTRINO_CMAKE_DIR}/deps/musac.cmake)
neutrino_fetch_musac()

if(NEUTRINO_NEUTRINO_ENABLE_UI)
    include(${NEUTRINO_CMAKE_DIR}/deps/nuklearpp.cmake)
    neutrino_fetch_nuklearpp()
endif()

FetchContent_Declare(pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG v1.14
    GIT_SHALLOW TRUE
    # pugixml pins cmake_minimum_required(VERSION 3.5); CMake >= 4 deprecates < 3.10.
    # Bump it to 3.10...3.31, like the other deps (see neutrino-cmake xsimd/SDL2).
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${NEUTRINO_CMAKE_DIR}/patches/patch_cmake_minimum.cmake
)
FetchContent_MakeAvailable(pugixml)

FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

if(NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD)
    set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_CONTRIB OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_COMPRESSION OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_DECOMPRESSION ON CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_DICTBUILDER OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_DEPRECATED OFF CACHE BOOL "" FORCE)
    set(ZSTD_LEGACY_SUPPORT OFF CACHE BOOL "" FORCE)
    set(ZSTD_MULTITHREAD_SUPPORT OFF CACHE BOOL "" FORCE)
    set(ZSTDLIB_VISIBLE hidden CACHE STRING "" FORCE)
    set(ZSTDERRORLIB_VISIBLE hidden CACHE STRING "" FORCE)
    set(ZDICTLIB_VISIBLE hidden CACHE STRING "" FORCE)
    set(ZSTDLIB_STATIC_API hidden CACHE STRING "" FORCE)
    set(ZDICTLIB_STATIC_API hidden CACHE STRING "" FORCE)

    FetchContent_Declare(zstd
        GIT_REPOSITORY https://github.com/facebook/zstd.git
        GIT_TAG v1.5.6
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR build/cmake
        # zstd's build system lives in build/cmake and pins
        # cmake_minimum_required(VERSION 3.5 FATAL_ERROR); CMake >= 4 deprecates < 3.10.
        PATCH_COMMAND ${CMAKE_COMMAND} -DPATCH_FILE=build/cmake/CMakeLists.txt
                      -P ${NEUTRINO_CMAKE_DIR}/patches/patch_cmake_minimum.cmake
    )
    FetchContent_MakeAvailable(zstd)

    if(TARGET libzstd_static)
        set_target_properties(libzstd_static
            PROPERTIES
            POSITION_INDEPENDENT_CODE ON
            C_VISIBILITY_PRESET hidden
        )
    endif()
endif()

# ============================================================================
# Output directories
# ============================================================================

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ============================================================================
# Build-time tools for neutrino's clients
# ============================================================================
# neutrino_embed_files(): embed files into a target as C++ arrays, through bin2c (built for
# the host when cross-compiling). Defined here, so every project that adds neutrino has it.
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/neutrino_embed.cmake)

# ============================================================================
# Subdirectories
# ============================================================================

add_subdirectory(src)

if(NEUTRINO_NEUTRINO_BUILD_TESTS)
    include(${NEUTRINO_CMAKE_DIR}/deps/doctest.cmake)
    neutrino_fetch_doctest()

    enable_testing()
    add_subdirectory(test)
endif()

if(NEUTRINO_NEUTRINO_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(NEUTRINO_NEUTRINO_BUILD_TUTORIALS)
    add_subdirectory(tutorials)
endif()


add_subdirectory(games)
add_subdirectory(demos)

# ============================================================================
# Summary
# ============================================================================

neutrino_is_top_level(_is_top_level)
if(_is_top_level)
    neutrino_print_options(neutrino)
endif()
