add_executable(neutrino_tutorial_drawing_09_scrolling
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_09_scrolling
    PRIVATE
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_09_scrolling PRIVATE cxx_std_20)
