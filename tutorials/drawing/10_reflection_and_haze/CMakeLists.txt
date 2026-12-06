add_executable(neutrino_tutorial_drawing_10_reflection
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_10_reflection
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_10_reflection PRIVATE cxx_std_20)
