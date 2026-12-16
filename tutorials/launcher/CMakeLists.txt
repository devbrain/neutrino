# The launcher's cards and the tutorials in them; the smoke test (test/tutorials) runs it too.
add_library(neutrino_tutorials_launcher STATIC
    launcher.cc
)

target_link_libraries(neutrino_tutorials_launcher
    PUBLIC
    neutrino_tutorial_card
    PRIVATE
    neutrino_tutorial_drawing_01_primitives
    neutrino_tutorial_drawing_04_render_textures
    neutrino_tutorial_drawing_05_colors
    neutrino_tutorial_drawing_06_layers
    neutrino_tutorial_drawing_07_blend_modes
    neutrino_tutorial_drawing_08_shake
    neutrino_tutorial_drawing_09_scrolling
    neutrino_tutorial_drawing_10_reflection
    neutrino_tutorial_drawing_11_pause_overlay
    neutrino_tutorial_drawing_12_night_lake
    neutrino_tutorial_drawing_13_lines_curves_and_fills
    neutrino_tutorial_drawing_14_ui_panel
    neutrino_tutorial_drawing_15_meshes_and_effects
    neutrino_tutorial_drawing_16_layer_effects_and_transitions
)

target_compile_features(neutrino_tutorials_launcher PRIVATE cxx_std_20)

add_executable(neutrino_tutorials
    main.cc
)

target_link_libraries(neutrino_tutorials
    PRIVATE
    neutrino_tutorials_launcher
)

target_compile_features(neutrino_tutorials PRIVATE cxx_std_20)
