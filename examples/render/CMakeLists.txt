include(neutrino_embed)

add_executable(neutrino_render_demo
        render_demo.cc
)

target_link_libraries(neutrino_render_demo
        PRIVATE
        neutrino::neutrino
)

target_compile_features(neutrino_render_demo PRIVATE cxx_std_20)

neutrino_embed_files(neutrino_render_demo
        FILES     ${CMAKE_CURRENT_SOURCE_DIR}/assets/rotozoom.bmp
        NAMESPACE assets
)
