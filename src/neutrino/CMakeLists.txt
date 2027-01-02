# ============================================================================
# Neutrino Library Target
# ============================================================================
#
# The library is described as a set of subsystems, then built from all of them at once.
#
#   neutrino_subsystem(<name> [DIR <dir>] [PUBLIC <headers>...] [PRIVATE <files>...])
#
#   DIR      the subsystem's folder; defaults to <name>. "." is the library root.
#   PUBLIC   public headers, relative to include/neutrino/<dir>.
#   PRIVATE  sources and internal headers, relative to src/neutrino/<dir>.
#
# Each call appends to NEUTRINO_SOURCES; add_library() below takes the whole list.

include(GenerateExportHeader)

set(NEUTRINO_SOURCES)

function(neutrino_subsystem name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "DIR" "PUBLIC;PRIVATE")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "neutrino_subsystem(${name}): unexpected arguments: ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT DEFINED arg_DIR)
        set(arg_DIR ${name})
    endif()
    set(files)
    foreach(f IN LISTS arg_PUBLIC)
        list(APPEND files ${PROJECT_SOURCE_DIR}/include/neutrino/${arg_DIR}/${f})
    endforeach()
    foreach(f IN LISTS arg_PRIVATE)
        list(APPEND files ${CMAKE_CURRENT_SOURCE_DIR}/${arg_DIR}/${f})
    endforeach()
    set(NEUTRINO_SOURCES ${NEUTRINO_SOURCES} ${files} PARENT_SCOPE)
endfunction()

# ----------------------------------------------------------------------------
# Subsystems
# ----------------------------------------------------------------------------

neutrino_subsystem(core DIR .
    PUBLIC
        application.hh
        coordinates.hh
        durations.hh
        entry_point.hh
        geometry_types.hh
        neutrino.hh
        program_folder.hh
        random.hh
        user_storage.hh
        window.hh
    PRIVATE
        application.cc
        application_internals.hh
        program_folder.cc
        program_folder_internals.hh
        random.cc
        user_storage.cc
        user_storage_state.hh
        window.cc
)

neutrino_subsystem(detail
    PUBLIC
        enum.hh
        hash.hh
        id_strong_type.hh
        generic_handle.hh
        overloaded.hh
    PRIVATE
        hash.cc
        generic_handle_factory.hh
)

neutrino_subsystem(utils
    PRIVATE
        encoding.cc
        encoding.hh
        json.cc
        json.hh
        lru.hh
)

neutrino_subsystem(events
        PRIVATE
            event_types.hh
            detail/events.cc
            detail/events.hh
)


neutrino_subsystem(services
    PRIVATE
        application_scoped.cc
        application_scoped.hh
        service_access.hh
        service_locator.cc
        service_locator.hh
)

neutrino_subsystem(input
    PUBLIC
        gamepad_button.hh
        hotkey.hh
        input.hh
        input_snapshot.hh
        keys.hh
        mouse_click.hh
        mouse_pointer.hh
        action_id.hh
        action.hh
        action_bindings.hh
        binding.hh
    PRIVATE
        gamepad_button.cc
        gamepads.cc
        gamepads.hh
        hotkey.cc
        input_snapshot.cc
        modifier_match.hh
        mouse_click.cc
        mouse_pointer.cc
        mouse_pointer_state.hh
        action_tables.cc
        action_tables.hh
        action.cc
        action_access.hh
        action_bindings.cc
        binding.cc
        binding_text.hh
        key_names.hh
)

neutrino_subsystem(physics
    PUBLIC
        physics.hh
        geometry/clip.hh
        geometry/distance.hh
        geometry/enclose.hh
        geometry/overlap.hh
        geometry/shapes.hh
        geometry/sweep.hh
        geometry/translate.hh
        geometry/triangle.hh
        geometry/types.hh
        geometry/units.hh
        collide/aabb_tree_node.hh
        collide/aabb_tree_storage.hh
        collide/dynamic_aabb_tree.hh
        collide/grid.hh
        collide/sorted_array.hh
        collide/world.hh
        collide/world_internal.hh
        collide/world_types.hh
)

neutrino_subsystem(scene
    PUBLIC
        base_scene.hh
        builtin_transitions.hh
        scene_stack.hh
        transition.hh
    PRIVATE
        base_scene.cc
        builtin_transitions.cc
        running_transition.cc
        running_transition.hh
        scenes_manager.cc
        scenes_manager.hh
        scene_context_access.hh
        scene_context_access.cc
        scene_frame.cc
        scene_frame.hh
        screenshot.cc
        transition_math.hh
)

neutrino_subsystem(audio
    PUBLIC
        audio.hh
        music_stream.hh
        pc_speaker.hh
        sound_effect.hh
    PRIVATE
        callback_relay.hh
        memory_io.cc
        memory_io.hh
        music_stream.cc
        pc_speaker.cc
        pc_speaker_access.hh
        sdl_io_stream.cc
        sdl_io_stream.hh
        sound_effect.cc
        sound_system.cc
        sound_system.hh
)

neutrino_subsystem(video
    PUBLIC
        alpha_mode.hh
        anchor.hh
        blend_mode.hh
        canvas.hh
        color.hh
        flip_mode.hh
        line_style.hh
        device.hh
        atlas.hh
        image.hh
        painter.hh
        sprite.hh
        text.hh
        texture.hh
        with_blocks.hh
        world.hh
    PRIVATE
        device.cc
        draw_failures.cc
        draw_failures.hh
        fullscreen.cc
        fullscreen.hh
        window_access.hh
        sdl/blend_mode_sdl.hh
        sdl/flip_mode_sdl.hh
        sdl/line_style_sdl.hh
)

neutrino_subsystem(video_canvas DIR video/canvas
    PUBLIC
        canvas.hh
        pixel_color.hh
    PRIVATE
        canvas.cc
        canvas_core.cc
        canvas_core.hh
        pixel_color.cc
)

neutrino_subsystem(video_texture DIR video/texture
    PUBLIC
        screenshot.hh
        texture.hh
        texture_pool_stats.hh
    PRIVATE
        target_geometry.cc
        target_geometry.hh
        texture.cc
        texture_allocator.cc
        texture_allocator.hh
        texture_handle.cc
        texture_handle.hh
        texture_spec.hh
        texture_table.cc
        texture_table.hh
)

neutrino_subsystem(video_painter DIR video/painter
    PUBLIC
        camera.hh
        composition.hh
        draw_curves.hh
        draw_geometry.hh
        draw_lines.hh
        draw_mesh.hh
        draw_picture.hh
        draw_texture.hh
        layer_id.hh
        layer_ops.hh
        layer_settings.hh
        layer_style.hh
        mesh_effects.hh
        painter_state.hh
        primitives.hh
    PRIVATE
        camera.cc
        camera_projection.hh
        canvas_binding.hh
        composite_draw.cc
        composite_draw.hh
        composition.cc
        draw_common.cc
        draw_common.hh
        draw_curves.cc
        draw_geometry.cc
        draw_lines.cc
        draw_mesh.cc
        draw_picture.cc
        draw_texture.cc
        draw_world.cc
        layer_id.cc
        layer_ops.cc
        layer_stack.cc
        layer_stack.hh
        line_mesh.cc
        line_mesh.hh
        mesh_clamp.hh
        mesh_effects.cc
        mesh_lay.cc
        mesh_lay.hh
        painter_context.cc
        painter_context.hh
        painter_state.cc
        painter_state_stack.cc
        painter_state_stack.hh
        polygon_fill.hh
        primitives.cc
        scene_canvas.cc
        scene_canvas.hh
        texture_target.cc
        triangle_raster.cc
        triangle_raster.hh
)

neutrino_subsystem(video_image DIR video/image
    PUBLIC
        bitmask.hh
        image.hh
        image_bank.hh
        image_bank_builder.hh
        image_builder.hh
        image_loader.hh
        image_slicer.hh
        palette.hh
        palette_builder.hh
    PRIVATE
        bitmask.cc
        exact_copy.cc
        exact_copy.hh
        image_bank_builder.cc
        image_builder.cc
        image_decode.hh
        image_loader.cc
        image_slicer.cc
        palette.cc
        palette_builder.cc
)

neutrino_subsystem(video_atlas DIR video/atlas
    PUBLIC
        atlas.hh
        atlas_id.hh
        image_atlas.hh
        picture_loader.hh
    PRIVATE
        atlas.cc
        atlas_registration.hh
        image_atlas.cc
        image_atlas_access.hh
        picture_loader.cc
        shelf_packer.hh
        texture_registry.cc
        texture_registry.hh
)

neutrino_subsystem(video_sprite DIR video/sprite
    PUBLIC
        draw_sprite.hh
        sprite.hh
        sprite_instance.hh
    PRIVATE
        draw_sprite.cc
        sprite.cc
        sprite_instance.cc
        sprite_registry.cc
        sprite_registry.hh
)

# The tile world, and the old sprite layer it draws with until the world's refactor replaces both.
neutrino_subsystem(video_world DIR video/world
    PUBLIC
        resource_cache.hh
        sprite_animation.hh
        sprite_appearance.hh
        sprite_sheet.hh
        sprite_state.hh
        tileset_bundle.hh
        world_renderer.hh
    PRIVATE
        draw_sheet_sprite.cc
        draw_sheet_sprite.hh
        image_identity.cc
        image_identity.hh
        map_cells.cc
        map_cells.hh
        resource_cache.cc
        resource_cache_core.hh
        resource_registry.hh
        sprite_animation.cc
        sprite_builders.cc
        sprite_builders.hh
        sprite_sheet.cc
        sprite_state.cc
        sprites_manager.cc
        sprites_manager.hh
        tileset_bundle.cc
        world_renderer.cc
)

neutrino_subsystem(world
    PUBLIC
        content_key.hh
        tmx_loader.hh
        world.hh
        world_common.hh
        world_layers.hh
        world_tileset.hh
    PRIVATE
        tmx_loader.cc
        world.cc
        tmx/component.cc
        tmx/component.hh
        tmx/decompressor.cc
        tmx/decompressor.hh
        tmx/encoding.cc
        tmx/encoding.hh
        tmx/image.cc
        tmx/image.hh
        tmx/layers.cc
        tmx/layers.hh
        tmx/node.cc
        tmx/node.hh
        tmx/objects.cc
        tmx/objects.hh
        tmx/parser.cc
        tmx/parser.hh
        tmx/sinfl.h
        tmx/tilesets.cc
        tmx/tilesets.hh
        tmx/world_parser.cc
        tmx/world_parser.hh
)

neutrino_subsystem(simplex
    PUBLIC
        application.hh
        entry_point.hh
    PRIVATE
        application.cc
        entry_point.cc
        detail/application_access.hh
        detail/application_adapter.cc
        detail/application_adapter.hh
        detail/screen.cc
        detail/screen.hh
        detail/simplex_scene.cc
        detail/simplex_scene.hh
)

neutrino_subsystem(text DIR video/text
        PUBLIC
            glyph_atlas.hh
            font.hh
            text_layout.hh
            glyph_mapping.hh
            draw_text.hh
        PRIVATE
            draw_text.cc
            glyph_atlas.cc
            glyph_atlas_access.hh
            glyph_mapping_access.hh
            font.cc
            fixed26_6.hh
            fonts_manager.cc
            fonts_manager.hh
            onyx_bitmap_font.cc
            onyx_bitmap_font.hh
            onyx_scalable_font.cc
            onyx_scalable_font.hh
            text_layout.cc
            text_layout_engine.cc
            text_layout_engine.hh
            glyph_mapping.cc
)

neutrino_subsystem(fs
        PUBLIC
            directory.hh
            directory_source.hh
            file.hh
            file_stream.hh
            name_pattern.hh
        PRIVATE
            directory.cc
            directory_source.cc
            file.cc
            file_stream.cc
            folder.cc
            folder.hh
            name_pattern.cc
            stream_buffs/bounded_stream_buffer.hh
            stream_buffs/disk_stream_buffer.cc
            stream_buffs/disk_stream_buffer.hh
            stream_buffs/memory_stream_buffer.cc
            stream_buffs/memory_stream_buffer.hh
            directory_sources/disk_source.cc
            directory_sources/disk_source.hh
            directory_sources/memory_source.cc
            directory_sources/memory_source.hh
)

if(NEUTRINO_NEUTRINO_ENABLE_UI)
    neutrino_subsystem(ui
        PUBLIC
            engine_types.hh
            ui.hh
            ui_id.hh
        PRIVATE
            scene_uis.cc
            scene_uis.hh
            ui.cc
            ui_draw.cc
            ui_draw.hh
            ui_fonts.cc
            ui_fonts.hh
            ui_images.cc
            ui_images.hh
            ui_state.cc
            ui_state.hh
    )
endif()

# ----------------------------------------------------------------------------
# Private dependencies
# ----------------------------------------------------------------------------
# Libraries only the engine's sources use. No public header includes them, so neutrino_objects
# links them PRIVATE (below), and they are fetched here, not with the public ones in the
# top-level CMakeLists.txt. Each is one target for the whole build: a game that uses one too
# (KE, IT and Luxor read with bstream, Luxor parses JSON) links that target, and a project that
# adds neutrino and has fetched one first keeps its copy. bstream comes through neutrino-cmake's
# recipe, which leaves BSTREAM_WITH_BOOST_PFR (reading whole structs) to the project: off unless
# set first, as neither the engine nor its games read structs.

function(neutrino_fetch_private_dependencies)
    # Their targets stay in the IDE's Dependencies folder; src/ sets Engine.
    set(CMAKE_FOLDER "Dependencies")
    include(FetchContent)

    include(${NEUTRINO_CMAKE_DIR}/deps/bstream.cmake)
    neutrino_fetch_bstream()

    include(${NEUTRINO_CMAKE_DIR}/deps/utf8proc.cmake)
    neutrino_fetch_utf8proc()

    FetchContent_Declare(pugixml
        GIT_REPOSITORY https://github.com/zeux/pugixml.git
        GIT_TAG v1.14
        GIT_SHALLOW TRUE
        # pugixml pins cmake_minimum_required(VERSION 3.5); CMake >= 4 deprecates < 3.10.
        # Bump it to 3.10...3.31, like other deps (see neutrino-cmake's xsimd recipe).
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
endfunction()

neutrino_fetch_private_dependencies()

# ----------------------------------------------------------------------------
# Target
# ----------------------------------------------------------------------------

neutrino_library_type(neutrino _lib_type)

# The engine's sources are compiled once, into neutrino_objects, which carries all of the
# engine's build settings and dependencies. The library (static or shared) is made from those
# objects. The test binary links neutrino_objects directly, so it can reach internals that a
# shared, hidden-visibility libneutrino does not export.

add_library(neutrino_objects OBJECT ${NEUTRINO_SOURCES})
target_include_directories(neutrino_objects
        PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_features(neutrino_objects PUBLIC cxx_std_20)
target_link_libraries(neutrino_objects
        PUBLIC
        neutrino::sdlpp
        neutrino::musac
        musac::backend_sdl3
        musac::codecs
        neutrino::onyx_image
        neutrino::onyx_font
        PRIVATE
        neutrino::bstream
        nlohmann_json::nlohmann_json
        pugixml::pugixml
        utf8proc::utf8proc
)

# Narrow strings are UTF-8 on Windows too, in the engine and in every executable that links it
# directly or through PUBLIC links (CMake passes sources and compile options along those only), so
# std::filesystem::path("игра.png"), and a path made from the engine's UTF-8 text, name the right
# file; path::string() gives UTF-8 back. Two settings make it so, and a game does nothing for them:
# - MSVC reads the sources as UTF-8 and stores narrow literals as UTF-8 (/utf-8), the defaults of
#   GCC and Clang, clang-cl's too;
# - an executable runs with UTF-8 as its process code page (the activeCodePage manifest; Windows
#   10 version 1903 or later), which std::filesystem, the fstreams, the C runtime and the -A
#   functions read narrow strings in. Only executables get it: it is a setting of the process.
# The engine's own conversions do not count on either (utils/encoding.hh). MinGW programs get
# no manifest. An install(EXPORT) of neutrino would install the manifest and name it through
# $<INSTALL_INTERFACE:>.
if(MSVC)
        target_compile_options(neutrino_objects
                PUBLIC
                $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/utf-8>
                $<$<COMPILE_LANG_AND_ID:C,MSVC>:/utf-8>)
        target_sources(neutrino_objects
                INTERFACE
                $<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:${PROJECT_SOURCE_DIR}/cmake/utf8_code_page.manifest>)
endif()

if(NEUTRINO_NEUTRINO_ENABLE_UI)
        # Public: the UI's headers include lib_nuklearpp's, and a game calls nkx::.
        target_link_libraries(neutrino_objects
                PUBLIC
                neutrino::nuklearpp
                neutrino::nuklearpp_ui)
endif()

if(NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD)
        target_compile_definitions(neutrino_objects
                PRIVATE
                NEUTRINO_TMX_ENABLE_ZSTD)
        target_link_libraries(neutrino_objects
                PRIVATE
                libzstd_static)
endif()

add_library(neutrino ${_lib_type})
add_library(neutrino::neutrino ALIAS neutrino)
target_link_libraries(neutrino PUBLIC neutrino_objects)

if(_lib_type STREQUAL "SHARED")
        # Export only what is marked NEUTRINO_EXPORT. CMake defines neutrino_EXPORTS for the
        # sources of a shared target; the objects are compiled in neutrino_objects, so define it there.
        set_target_properties(neutrino_objects PROPERTIES
                POSITION_INDEPENDENT_CODE ON
                CXX_VISIBILITY_PRESET hidden
                C_VISIBILITY_PRESET hidden
                VISIBILITY_INLINES_HIDDEN YES)
        target_compile_definitions(neutrino_objects PRIVATE neutrino_EXPORTS)
        set_target_properties(neutrino PROPERTIES
                CXX_VISIBILITY_PRESET hidden
                C_VISIBILITY_PRESET hidden
                VISIBILITY_INLINES_HIDDEN YES)
        # Static private dependencies (pugixml, utf8proc, zstd) are linked in; keep their symbols out of
        # the .so's exports.
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT APPLE)
                target_link_options(neutrino PRIVATE "LINKER:--exclude-libs,ALL")
        endif()
endif()

generate_export_header(neutrino
        BASE_NAME NEUTRINO
        EXPORT_FILE_NAME ${PROJECT_BINARY_DIR}/include/neutrino/neutrino_export.h
)

# How this neutrino was built, for its headers and its clients (neutrino_config.h).
set(NEUTRINO_WITH_UI ${NEUTRINO_NEUTRINO_ENABLE_UI})
configure_file(${PROJECT_SOURCE_DIR}/cmake/neutrino_config.h.in
        ${PROJECT_BINARY_DIR}/include/neutrino/neutrino_config.h)
