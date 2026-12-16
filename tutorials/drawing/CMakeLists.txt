# Parts 2 and 3 draw sprites with the sprite API that is being redone (sprite_layer_plan.md):
# programs of their own until then.
add_subdirectory(02_batches_and_ordering)
add_subdirectory(03_camera_and_parallax)

# The other parts are in the launcher (tutorials/launcher): each is a library with its scene
# and its card. The launcher's cards are a UI, so they are built with it only.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    add_subdirectory(01_primitives_and_ui)
    add_subdirectory(04_render_textures)
    add_subdirectory(05_colors)

    # The pictures tutorials 06-12 and 16 draw into their layers (common/night_lake.hh).
    add_library(neutrino_tutorial_drawing_night_lake INTERFACE)
    target_include_directories(neutrino_tutorial_drawing_night_lake INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/common)
    target_link_libraries(neutrino_tutorial_drawing_night_lake INTERFACE neutrino::neutrino)

    add_subdirectory(06_layers)
    add_subdirectory(07_blend_modes)
    add_subdirectory(08_shake_and_transitions)
    add_subdirectory(09_scrolling_layers)
    add_subdirectory(10_reflection_and_haze)
    add_subdirectory(11_pause_overlay)
    add_subdirectory(12_night_lake)

    # The board tutorials 15 and 16 turn in 3-D (common/brix_board.hh).
    add_library(neutrino_tutorial_drawing_brix_board INTERFACE)
    target_include_directories(neutrino_tutorial_drawing_brix_board INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/common)
    target_link_libraries(neutrino_tutorial_drawing_brix_board INTERFACE neutrino::neutrino)

    add_subdirectory(13_lines_curves_and_fills)
    add_subdirectory(14_ui_panel)
    add_subdirectory(15_meshes_and_effects)
    add_subdirectory(16_layer_effects_and_transitions)
endif()
