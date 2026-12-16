# Its scenes and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_16_layer_effects_and_transitions STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_16_layer_effects_and_transitions
    PRIVATE
    neutrino_tutorial_card
    neutrino_tutorial_drawing_night_lake
    neutrino_tutorial_drawing_brix_board
)

target_compile_features(neutrino_tutorial_drawing_16_layer_effects_and_transitions PRIVATE cxx_std_20)
