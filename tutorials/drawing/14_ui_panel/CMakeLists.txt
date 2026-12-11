add_executable(neutrino_tutorial_drawing_14_ui_panel
    main.cc
)

target_link_libraries(neutrino_tutorial_drawing_14_ui_panel
    PRIVATE
    neutrino::neutrino
)

target_compile_features(neutrino_tutorial_drawing_14_ui_panel PRIVATE cxx_std_20)
