# =============================================================================
# Neutrino Test Suite
# =============================================================================

set(CMAKE_FOLDER "Tests")

add_executable(neutrino_tests
        physics/test_collide.cc
        physics/test_enclose.cc
        physics/test_triangle.cc

        physics/test_aabb_tree.cc
        physics/test_grid.cc
        physics/test_sorted_array.cc
        physics/test_units.cc
        physics/test_world.cc
        physics/test_world_carriers.cc
        physics/test_world_entity_dedup.cc
        physics/test_world_footing.cc
        physics/test_world_grid.cc
        physics/test_world_multihit.cc
        physics/test_world_queries.cc
        physics/test_world_run.cc
        physics/test_world_slide.cc
        physics/test_world_snap.cc
        physics/test_world_stepup.cc
        physics/test_world_swept_triggers.cc

        test_main.cc
        test_coordinates.cc
        test_application_arguments.cc
        test_close_request.cc
        test_program_folder.cc
        test_random.cc
        test_user_storage.cc
        test_window.cc

        audio/test_audio.cc
        scene/test_base_scene.cc
        scene/test_scenes_manager.cc
        scene/test_scene_frame.cc
        scene/test_compositor.cc
        scene/test_layer_effects.cc
        scene/test_transitions.cc
        scene/test_builtin_transitions.cc
        input/test_input.cc
        input/test_input_snapshot.cc
        input/test_action.cc
        input/test_binding.cc
        input/test_action_table.cc
        input/test_mouse_pointer.cc

        events/test_events.cc

        fs/test_file_stream.cc
        fs/test_disk_source.cc
        fs/test_directory_rules.cc
        fs/test_name_pattern.cc
        fs/test_memory_source.cc

        video/test_bitmask.cc
        video/test_draw.cc
        video/test_triangle_raster.cc
        video/test_draw_geometry.cc
        video/test_draw_mesh.cc
        video/test_mesh_effects.cc
        video/test_draw_lines.cc
        video/test_draw_curves.cc
        video/test_draw_picture.cc
        video/test_camera.cc
        video/test_world_shapes.cc
        video/test_sprite.cc
        video/test_sprite_instance.cc
        video/test_color.cc
        video/test_palette.cc
        video/test_palette_builder.cc
        video/test_image_builder.cc
        video/test_image_copy.cc
        video/test_image_bank_builder.cc
        video/test_image_slicer.cc
        video/test_shelf_packer.cc
        video/test_build_atlas.cc
        video/test_atlas.cc
        video/test_load_picture.cc
        video/test_glyph_atlas.cc
        video/test_font.cc
        video/test_text_layout.cc
        video/test_draw_text.cc
        video/test_canvas.cc
        video/test_canvas_target.cc
        video/test_texture.cc
        video/test_texture_allocator.cc
        video/test_texture_loss.cc
        video/test_blend_mode.cc
        video/test_line_style.cc
        video/test_painter_state.cc
        video/test_layer_stack.cc
        video/test_scene_canvas.cc
        video/test_window_presentation.cc
        video/test_fullscreen.cc
        video/test_glyph_mapping.cc
        video/test_glyph_bank_fonts.cc
        video/test_scalable_font.cc
        video/test_scaled_text.cc
        video/world/test_tileset_bundle.cc
        video/world/test_sprite_sheet.cc
        video/world/test_sprite_animation.cc
        video/world/test_sprite_state.cc
        video/world/test_sprite_builders.cc
        video/world/test_resource_cache.cc
        video/world/test_resource_cache_core.cc
        video/world/test_world_renderer.cc
        video/world/test_map_cells.cc
        video/world/test_world_draw.cc

        world/test_tmx_loader.cc
        world/test_tile_resolution.cc

        detail/test_hash.cc
        detail/test_content_hash.cc
        detail/test_enum.cc
        detail/test_application_scoped.cc
        detail/test_generic_handle.cc

        utils/test_lru.cc
        utils/test_encoding.cc

        tools/test_bin2c.cc
)

target_include_directories(neutrino_tests
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${PROJECT_SOURCE_DIR}/src/neutrino
)

# The engine's objects rather than the library: tests reach internals that a shared,
# hidden-visibility libneutrino does not export.
target_link_libraries(neutrino_tests
        PRIVATE
        neutrino_objects
        doctest::doctest
)

target_compile_definitions(neutrino_tests
        PRIVATE
        NEUTRINO_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/world/data"
        NEUTRINO_FONT_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/video/data/fonts"
        # The program's own file name, which program_folder() holds (test_program_folder.cc)
        NEUTRINO_TESTS_FILE_NAME="$<TARGET_FILE_NAME:neutrino_tests>"
)

if(NEUTRINO_NEUTRINO_TMX_ENABLE_ZSTD)
        target_compile_definitions(neutrino_tests
                PRIVATE
                NEUTRINO_TMX_ENABLE_ZSTD)
endif()

# Files embedded by bin2c, as a client embeds them (tools/test_bin2c.cc).
neutrino_embed_files(neutrino_tests
        NAMESPACE neutrino_test::embedded
        FILES tools/embed/hello.txt tools/embed/bytes.bin tools/embed/empty.bin)
neutrino_embed_files(neutrino_tests
        SYMBOL renamed_hello
        FILES tools/embed/hello.txt)
target_compile_definitions(neutrino_tests
        PRIVATE
        NEUTRINO_EMBED_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tools/embed")

if(NEUTRINO_NEUTRINO_ENABLE_UI)
        target_sources(neutrino_tests PRIVATE ui/test_ui.cc)
endif()

add_test(NAME neutrino_tests COMMAND neutrino_tests)

# Game formats are tested with literal wire bytes, independently of the writer.
add_executable(game_format_tests test_main.cc test_game_formats.cc)
target_link_libraries(game_format_tests PRIVATE ke_format it_format doctest::doctest)
add_test(NAME game_format_tests COMMAND game_format_tests)

# Exercise the public entry macro separately from the main engine test process. The engine's
# objects, as neutrino_tests: the tests drive the frame through the simplex internals.
add_executable(simplex_entry_tests test_main.cc simplex/test_entry_point.cc)
target_include_directories(simplex_entry_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/neutrino)
target_link_libraries(simplex_entry_tests PRIVATE neutrino_objects doctest::doctest)
add_test(NAME simplex_entry_tests COMMAND simplex_entry_tests)

# The tutorials' launchers, run headless (tutorials/launcher_run.hh). They link the public
# library, as the tutorials do, so the engine is in the process once.
if(NEUTRINO_NEUTRINO_BUILD_TUTORIALS AND NEUTRINO_NEUTRINO_ENABLE_UI)
    # The drawing series: every part opens, runs and goes back on Escape.
    add_executable(neutrino_tutorials_tests test_main.cc tutorials/test_launcher.cc)
    target_include_directories(neutrino_tutorials_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tutorials)
    target_link_libraries(neutrino_tutorials_tests PRIVATE neutrino_tutorials_drawing doctest::doctest)
    add_test(NAME neutrino_tutorials_tests COMMAND neutrino_tutorials_tests)
    set_tests_properties(neutrino_tutorials_tests PROPERTIES TIMEOUT 300)

    # The How-to recipes (tutorials/howto), a test program per page, with the page's recipes only:
    # each recipe opens, runs and goes back on Escape. Each program's skipped "pictures" case
    # takes the page's pictures (tutorials/howto/recipes.hh).
    foreach(page IN ITEMS hud_and_text panels_and_menus maps selection_and_overlays effects
                          screens_and_transitions)
        add_executable(neutrino_howto_${page}_tests test_main.cc tutorials/howto/test_${page}.cc)
        target_include_directories(neutrino_howto_${page}_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tutorials ${CMAKE_CURRENT_SOURCE_DIR}/tutorials/howto)
        target_link_libraries(neutrino_howto_${page}_tests PRIVATE neutrino_howto_${page} doctest::doctest)
        add_dependencies(neutrino_howto_${page}_tests neutrino_tutorials_assets)
        add_test(NAME neutrino_howto_${page}_tests COMMAND neutrino_howto_${page}_tests)
        set_tests_properties(neutrino_howto_${page}_tests PROPERTIES TIMEOUT 300)
    endforeach()
endif()

# This target uses SDL's generated main, including the normal platform bootstrap.
add_executable(simplex_entry_smoke simplex/entry_point_smoke.cc)
target_link_libraries(simplex_entry_smoke PRIVATE neutrino)
add_test(NAME simplex_entry_smoke COMMAND simplex_entry_smoke)
set_tests_properties(simplex_entry_smoke PROPERTIES
        TIMEOUT 15
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy;SDL_RENDER_DRIVER=software")

# Client code never needs to spell sdlpp. Fails on any `sdlpp::` in a public header
# (outside lines marked sdlpp-ok) or any sdlpp spelling in tutorials/examples/docs.
add_test(NAME sdlpp_seal
         COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DMODE=fail
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_sdlpp_seal.cmake)

# Programs built on neutrino never use onyx_font directly: fails on any onyx_font in games/,
# demos/, tutorials/ or examples/, outside the files check_onyx_font_seal.cmake allows.
add_test(NAME onyx_font_seal
         COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DMODE=fail
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_onyx_font_seal.cmake)

# Guard: the video module's directories depend only downward (check_video_layers.cmake lists the
# order: root, image, texture, atlas, painter, text / sprite, world / canvas).
add_test(NAME video_layers
         COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DMODE=fail
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_video_layers.cmake)
