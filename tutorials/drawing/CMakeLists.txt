# The drawing series: a file per part.
#
# Parts 2 and 3 draw sprites with the sprite API that is being redone (sprite_layer_plan.md):
# programs of their own until then.
add_executable(neutrino_tutorial_drawing_02_batches 02_batches_and_ordering.cc)
add_executable(neutrino_tutorial_drawing_03_camera 03_camera_and_parallax.cc)
foreach(target IN ITEMS neutrino_tutorial_drawing_02_batches neutrino_tutorial_drawing_03_camera)
    target_link_libraries(${target} PRIVATE neutrino::neutrino)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE NEUTRINO_TUTORIAL_ASSET_DIR="${NEUTRINO_TUTORIALS_ASSET_DIR}")
endforeach()

# The other parts run in the launcher, neutrino_tutorials: a card for each part, which opens
# its scene. The cards are a UI (render_model.md R59), so the launcher and its parts are built
# only with NEUTRINO_NEUTRINO_ENABLE_UI.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    # The launcher and its parts, one object library: each part's card registers itself
    # (launcher/tutorials.hh), and an object library's objects all go into the programs that
    # link it, neutrino_tutorials and the smoke test (test/tutorials), where a static library's
    # would be dropped, as nothing names them. A new part is its file and its line here.
    add_library(neutrino_tutorials_launcher OBJECT
        launcher/launcher.cc
        01_primitives_and_ui.cc
        04_render_textures.cc
        05_colors.cc
        06_layers.cc
        07_blend_modes.cc
        08_shake_and_transitions.cc
        09_scrolling_layers.cc
        10_reflection_and_haze.cc
        11_pause_overlay.cc
        12_night_lake.cc
        13_lines_curves_and_fills.cc
        14_ui_panel.cc
        15_meshes_and_effects.cc
        16_layer_effects_and_transitions.cc
    )

    target_include_directories(neutrino_tutorials_launcher
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/launcher
        PRIVATE
        # What several parts draw: the night lake (06-12 and 16), the brix board (15 and 16),
        # and hash01() (14, 15 and the board).
        ${CMAKE_CURRENT_SOURCE_DIR}/common
    )

    target_link_libraries(neutrino_tutorials_launcher PUBLIC neutrino::neutrino)
    target_compile_features(neutrino_tutorials_launcher PRIVATE cxx_std_20)

    add_executable(neutrino_tutorials launcher/main.cc)
    target_link_libraries(neutrino_tutorials PRIVATE neutrino_tutorials_launcher)
    target_compile_features(neutrino_tutorials PRIVATE cxx_std_20)
endif()
