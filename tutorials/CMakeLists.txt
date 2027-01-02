cmake_minimum_required(VERSION 3.20)

# The tutorials' assets, copied beside the programs into assets/ (bin/assets; bin/<config>/assets
# with a multi-config generator), where each program finds them through neutrino::program_folder()
# wherever it runs from. A changed file is copied again. A program that loads them depends on
# neutrino_tutorials_assets.
set(NEUTRINO_TUTORIALS_ASSETS arcade_platformer.png terrain.png coasts.png ASSET_SOURCE.txt)
get_property(neutrino_tutorials_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(neutrino_tutorials_multi_config)
    set(neutrino_tutorials_assets_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>/assets")
else()
    set(neutrino_tutorials_assets_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets")
endif()
set(neutrino_tutorials_asset_copies)
foreach(asset IN LISTS NEUTRINO_TUTORIALS_ASSETS)
    add_custom_command(
        OUTPUT "${neutrino_tutorials_assets_dir}/${asset}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${neutrino_tutorials_assets_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}"
                "${neutrino_tutorials_assets_dir}/${asset}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}"
        COMMENT "Copying the tutorials' ${asset} beside the programs"
        VERBATIM)
    list(APPEND neutrino_tutorials_asset_copies "${neutrino_tutorials_assets_dir}/${asset}")
endforeach()
add_custom_target(neutrino_tutorials_assets DEPENDS ${neutrino_tutorials_asset_copies})
set_target_properties(neutrino_tutorials_assets PROPERTIES FOLDER "Tutorials")

set(CMAKE_FOLDER "Tutorials/Platformer")
add_subdirectory(01_window_and_scene)
add_subdirectory(02_one_sprite)
add_subdirectory(03_keyboard_movement)

# The launcher the series share (launcher), the drawing series (drawing) and the How-to
# recipes (howto). The launcher's cards are a UI: it, and the series' parts that run in it, are
# built only with NEUTRINO_NEUTRINO_ENABLE_UI.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    set(CMAKE_FOLDER "Tutorials")
    add_subdirectory(launcher)
endif()
set(CMAKE_FOLDER "Tutorials/Drawing")
add_subdirectory(drawing)
set(CMAKE_FOLDER "Tutorials/How-to")
add_subdirectory(howto)

set(CMAKE_FOLDER "Examples")
add_subdirectory(simplex)
