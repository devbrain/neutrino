add_subdirectory(01_primitives_and_ui)
add_subdirectory(02_batches_and_ordering)
add_subdirectory(03_camera_and_parallax)
add_subdirectory(04_render_textures)
add_subdirectory(05_colors)

# The pictures tutorials 06-12 draw into their layers (common/night_lake.hh).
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

add_subdirectory(13_lines_curves_and_fills)

# The UI (render_model.md R59) is built only with NEUTRINO_NEUTRINO_ENABLE_UI.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    add_subdirectory(14_ui_panel)
endif()
