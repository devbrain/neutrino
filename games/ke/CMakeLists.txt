# -- ke_format: decode the on-disk KE files into plain data. Knows byte layouts and
#    images; knows nothing about neutrino's world/sprite systems. --
add_library(ke_format STATIC
        format/archive.cc
        format/archive.hh
        format/bob.cc
        format/bob.hh
        format/tab.cc
        format/tab.hh
        format/dig.cc
        format/dig.hh

)
target_include_directories(ke_format PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(ke_format PUBLIC neutrino PRIVATE neutrino::bstream)

# The game without its entry point, so tests can run it (tests/).
add_library(ke_game STATIC
        assets/backdrop.cc
        assets/backdrop.hh
        assets/sprites.cc
        assets/sprites.hh
        assets/registry.cc
        assets/registry.hh

        resources/resources.cc
        resources/resources.hh
        resources/cell.cc
        resources/cell.hh

        scenes/console_scene.cc
        scenes/console_scene.hh
        scenes/play_game_scene.cc
        scenes/play_game_scene.hh
        scenes/sprite_gallery_scene.cc
        scenes/sprite_gallery_scene.hh

        game/model.cc
        game/model.hh
        game/mechanics.cc
        game/mechanics.hh
        game/sfx.cc
        game/sfx.hh

        krypton_egg.cc
        krypton_egg.hh
)
target_link_libraries(ke_game PUBLIC ke_format neutrino PRIVATE neutrino::bstream)

add_executable(ke main.cc)
target_link_libraries(ke PRIVATE ke_game)

# Debug tool: every image resource of the archive as PNG (each BOB sheet as a labeled
# contact sheet). Decodes the BOB sheets straight from the archive, so it links ke_format,
# not ke_game and the game's resource container in it.
add_executable(ke_collage
        ke_collage.cc
)
target_link_libraries(ke_collage PRIVATE ke_format neutrino neutrino::bstream)

# Tests: the game run headless through its SDL callbacks, on its data folder.
if(NEUTRINO_NEUTRINO_BUILD_TESTS)
    add_executable(ke_tests
            tests/test_main.cc
            tests/ke_app.cc
            tests/ke_session.hh
            tests/test_console.cc
            tests/test_data_folder.cc
            tests/test_device_reset.cc
            tests/test_sheets.cc
    )
    target_link_libraries(ke_tests PRIVATE ke_game doctest::doctest)
    set_target_properties(ke_tests PROPERTIES FOLDER "Tests")
    add_test(NAME ke_tests COMMAND ke_tests)
endif()
