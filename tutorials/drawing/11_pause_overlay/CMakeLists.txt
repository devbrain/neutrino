# Its scene and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_11_pause_overlay STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_11_pause_overlay
    PRIVATE
    neutrino_tutorial_card
    neutrino_tutorial_drawing_night_lake
)

target_compile_features(neutrino_tutorial_drawing_11_pause_overlay PRIVATE cxx_std_20)
