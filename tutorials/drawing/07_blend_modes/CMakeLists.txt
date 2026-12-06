add_executable(neutrino_tutorial_drawing_07_blend_modes
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_07_blend_modes
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_07_blend_modes PRIVATE cxx_std_20)
