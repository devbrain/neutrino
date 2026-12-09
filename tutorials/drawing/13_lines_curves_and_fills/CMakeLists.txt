add_executable(neutrino_tutorial_drawing_13_lines_curves_and_fills
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_13_lines_curves_and_fills
    PRIVATE
    neutrino::neutrino
)

target_compile_features(neutrino_tutorial_drawing_13_lines_curves_and_fills PRIVATE cxx_std_20)
