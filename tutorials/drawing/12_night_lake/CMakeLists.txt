add_executable(neutrino_tutorial_drawing_12_night_lake
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_12_night_lake
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_12_night_lake PRIVATE cxx_std_20)
