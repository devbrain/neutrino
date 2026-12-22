add_executable(neutrino_tutorial_02_one_sprite
    main.cc
)

target_link_libraries(neutrino_tutorial_02_one_sprite
    PRIVATE
    neutrino::neutrino
)

target_compile_features(neutrino_tutorial_02_one_sprite PRIVATE cxx_std_20)

add_dependencies(neutrino_tutorial_02_one_sprite neutrino_tutorials_assets)
