# Its scene and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_15_meshes_and_effects STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_15_meshes_and_effects
    PRIVATE
    neutrino_tutorial_card
    neutrino_tutorial_drawing_brix_board
)

target_compile_features(neutrino_tutorial_drawing_15_meshes_and_effects PRIVATE cxx_std_20)
