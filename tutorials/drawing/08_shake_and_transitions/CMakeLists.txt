add_executable(neutrino_tutorial_drawing_08_shake
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_08_shake
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_08_shake PRIVATE cxx_std_20)
