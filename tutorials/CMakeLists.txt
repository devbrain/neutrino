cmake_minimum_required(VERSION 3.20)

set(NEUTRINO_TUTORIALS_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets")

set(CMAKE_FOLDER "Tutorials/Platformer")
add_subdirectory(01_window_and_scene)
add_subdirectory(02_one_sprite)
add_subdirectory(03_keyboard_movement)

# The launcher, neutrino_tutorials, shows the tutorials as cards and runs the one picked. A
# tutorial in it is a library: its scene, and its card (launcher/tutorials.hh). The cards are
# a UI (render_model.md R59), so the launcher and its tutorials are built only with
# NEUTRINO_NEUTRINO_ENABLE_UI.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    add_library(neutrino_tutorial_card INTERFACE)
    target_include_directories(neutrino_tutorial_card INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/launcher)
    target_link_libraries(neutrino_tutorial_card INTERFACE neutrino::neutrino)
endif()

set(CMAKE_FOLDER "Tutorials/Drawing")
add_subdirectory(drawing)

if(NEUTRINO_NEUTRINO_ENABLE_UI)
    set(CMAKE_FOLDER "Tutorials")
    add_subdirectory(launcher)
endif()

set(CMAKE_FOLDER "Examples")
add_subdirectory(simplex)
