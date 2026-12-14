# Its scene and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_13_lines_curves_and_fills STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_13_lines_curves_and_fills
    PRIVATE
    neutrino_tutorial_card
)

target_compile_features(neutrino_tutorial_drawing_13_lines_curves_and_fills PRIVATE cxx_std_20)
