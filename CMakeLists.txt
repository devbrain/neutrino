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
neutrino_is_top_level(_is_top_level)

# Like tests and examples, these programs are only built in a native standalone build.
cmake_dependent_option(NEUTRINO_NEUTRINO_BUILD_TUTORIALS
    "Build tutorial programs" ON "_is_top_level;NEUTRINO_RUNTIME_TOOLS_AVAILABLE" OFF)
cmake_dependent_option(NEUTRINO_NEUTRINO_BUILD_GAMES
    "Build the bundled games" ON "_is_top_level;NEUTRINO_RUNTIME_TOOLS_AVAILABLE" OFF)
cmake_dependent_option(NEUTRINO_NEUTRINO_BUILD_DEMOSCENE
    "Build the demoscene gallery" ON "_is_top_level;NEUTRINO_RUNTIME_TOOLS_AVAILABLE" OFF)

neutrino_option(
    NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD
    "Enable zstd-compressed TMX data support"
    ON)
# The UI: lib_nuklearpp's core and toolkit on a scene's layers, its input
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
# neutrino's public API exposes SDL (image = sdlpp::surface), sdlpp, musac, onyx_image,
# onyx_font and, with the UI, lib_nuklearpp. Static copies of them inside libneutrino.so would
# sit next to the program's own copies (two SDLs, two sets of global state), so in a shared
# build they are shared too.
# The private dependencies, fetched in src/neutrino/CMakeLists.txt, stay static: built
# position-independent, linked into the .so and hidden there (--exclude-libs).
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

# stb single-header libraries. Declared BEFORE onyx_image (which also pulls stb):
# FetchContent honours the first declaration, so pinning to a fixed commit here
# makes the stb version reproducible for both neutrino and onyx_image instead of
# tracking a moving master. neutrino itself does not use stb (atlases are packed by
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

if(NEUTRINO_NEUTRINO_BUILD_GAMES)
    add_subdirectory(games)
endif()

if(NEUTRINO_NEUTRINO_BUILD_DEMOSCENE)
    add_subdirectory(demos)
endif()

# ============================================================================
# The API reference
# ============================================================================
# neutrino_api_docs: Doxygen's HTML reference of the public headers, from their comments, in
# <build>/docs/api/html. The website links it at /api/, published beside the site.

if(NEUTRINO_NEUTRINO_BUILD_DOCS)
    find_package(Doxygen REQUIRED)
    set(DOXYGEN_PROJECT_NAME "Neutrino")
    set(DOXYGEN_PROJECT_NUMBER "${PROJECT_VERSION}")
    set(DOXYGEN_PROJECT_BRIEF "A C++20 game engine built on SDL3")
    set(DOXYGEN_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/docs/api")
    set(DOXYGEN_FILE_PATTERNS "*.hh")
    set(DOXYGEN_RECURSIVE YES)
    set(DOXYGEN_EXTRACT_ALL YES)
    set(DOXYGEN_STRIP_FROM_PATH "${CMAKE_CURRENT_SOURCE_DIR}/include")
    set(DOXYGEN_STRIP_FROM_INC_PATH "${CMAKE_CURRENT_SOURCE_DIR}/include")
    set(DOXYGEN_EXCLUDE_PATTERNS "*/detail/*")
    set(DOXYGEN_EXCLUDE_SYMBOLS "*::detail" "*::detail::*")
    set(DOXYGEN_BUILTIN_STL_SUPPORT YES)
    set(DOXYGEN_MACRO_EXPANSION YES)
    set(DOXYGEN_EXPAND_ONLY_PREDEF YES)
    set(DOXYGEN_PREDEFINED "NEUTRINO_EXPORT=" "NEUTRINO_NO_EXPORT=")
    set(DOXYGEN_WARN_LOGFILE "${CMAKE_CURRENT_BINARY_DIR}/docs/api/warnings.log")
    doxygen_add_docs(neutrino_api_docs
        "${CMAKE_CURRENT_SOURCE_DIR}/include/neutrino"
        COMMENT "The API reference, by Doxygen")
endif()

# ============================================================================
# Summary
# ============================================================================

if(_is_top_level)
    neutrino_print_options(neutrino)
endif()
