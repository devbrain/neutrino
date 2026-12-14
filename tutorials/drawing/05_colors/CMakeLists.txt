# Its scene and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_05_colors STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_05_colors
    PRIVATE
    neutrino_tutorial_card
)

target_compile_features(neutrino_tutorial_drawing_05_colors PRIVATE cxx_std_20)
