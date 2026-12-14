# Its scene and its card, for the launcher (tutorials/launcher).
add_library(neutrino_tutorial_drawing_04_render_textures STATIC
    tutorial.cc
)

target_link_libraries(neutrino_tutorial_drawing_04_render_textures
    PRIVATE
    neutrino_tutorial_card
)

target_compile_features(neutrino_tutorial_drawing_04_render_textures PRIVATE cxx_std_20)
