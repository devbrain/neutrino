add_executable(neutrino_tutorial_03_keyboard_movement
    main.cc
)

target_link_libraries(neutrino_tutorial_03_keyboard_movement
    PRIVATE
    neutrino::neutrino
)

target_compile_features(neutrino_tutorial_03_keyboard_movement PRIVATE cxx_std_20)

add_dependencies(neutrino_tutorial_03_keyboard_movement neutrino_tutorials_assets)
