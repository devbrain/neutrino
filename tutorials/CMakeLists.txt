cmake_minimum_required(VERSION 3.20)

set(NEUTRINO_TUTORIALS_ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets")

set(CMAKE_FOLDER "Tutorials/Platformer")
add_subdirectory(01_window_and_scene)
add_subdirectory(02_one_sprite)
add_subdirectory(03_keyboard_movement)

# The drawing series, and its launcher (drawing/launcher).
set(CMAKE_FOLDER "Tutorials/Drawing")
add_subdirectory(drawing)

set(CMAKE_FOLDER "Examples")
add_subdirectory(simplex)
