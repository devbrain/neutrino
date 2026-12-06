add_executable(neutrino_tutorial_drawing_06_layers
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_06_layers
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_06_layers PRIVATE cxx_std_20)
