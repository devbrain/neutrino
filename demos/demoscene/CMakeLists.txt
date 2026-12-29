# The demoscene gallery: a card for each effect, which opens it. The cards are a UI, so the
# gallery is built only with NEUTRINO_NEUTRINO_ENABLE_UI.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    # The launcher, the gallery and the effects, one object library: each effect's card
    # registers itself (effects.hh), and an object library's objects all go into the programs
    # that link it, neutrino_demo_demoscene and its tests (tests/), where a static
    # library's would be dropped, as nothing names them. A new effect is its file and its line
    # here; a card showing several programs' effects is a directory of them, a source each.
    add_library(neutrino_demoscene_launcher OBJECT
        launcher.hh
        launcher.cc
        screen.hh
        retrace_clock.hh
        retro_random.hh
        retro_program.hh
        retro_program.cc
        bas_3d.hh
        bas_3d.cc
        retro_gfx.hh
        retro_gfx.cc
        retro_model.hh
        retro_model.cc
        retro_poly.hh
        retro_poly.cc
        retro_assets.hh
        mode13h_program.hh
        mode13h_program.cc
        retrace_task.hh
        bas_program.hh
        bas_program.cc
        bas_pictures.hh
        bas_pictures.cc
        bas_logo.hh
        bas_logo.cc
        turbo_pascal_real.hh
        turbo_pascal_real.cc
        oldskewlish_program.hh
        oldskewlish_program.cc
        oldskewlish_gfx.hh
        oldskewlish_gfx.cc
        tunnel_texture.hh
        tunnel_texture.cc
        text_mode_canvas.hh
        text_mode_canvas.cc
        effects.hh
        effects.cc
        gallery_scene.hh
        gallery_scene.cc
        effects/effect_base.hh
        effects/wormhole_effect.cc
        effects/voxel_effect.cc
        effects/rotate3d_effect.cc
        effects/bobs_effect.cc
        effects/plasma/plasmas.hh
        effects/plasma/table_plasma.hh
        effects/plasma/table_plasma.cc
        effects/plasma/full_screen_plasma.cc
        effects/plasma/window_plasma.cc
        effects/plasma/assembler_plasma.cc
        effects/plasma/multi_wave_plasma.cc
        effects/plasma/plasma_effect.cc
        effects/stars_effect.cc
        effects/lens_effect.cc
        effects/fire/fires.hh
        effects/fire/fired_cube.cc
        effects/fire/firecube.cc
        effects/fire/convection_fire.cc
        effects/fire/fire_effect.cc
        effects/copper/coppers.hh
        effects/copper/color_mix_copper.cc
        effects/copper/metallic_copper.cc
        effects/copper/copper_effect.cc
        effects/dypp_effect.cc
        effects/julia_effect.cc
        effects/sinmap_effect.cc
        effects/checkerboard3d_effect.cc
        effects/fadeplot_effect.cc
        effects/trans_glass3d_effect.cc
        effects/dots_wave_effect.cc
        effects/bounce_effect.cc
        effects/field_lines_effect.cc
        effects/spiral_twister/spirals.hh
        effects/spiral_twister/spiral_scroller.cc
        effects/spiral_twister/amiga_spiral_scroller.cc
        effects/spiral_twister/spiral_twister.cc
        effects/spiral_twister/spiral_twister_effect.cc
        effects/radar_sweep_effect.cc
        effects/vectorballs_effect.cc
        effects/water_effect.cc
        effects/metaballs/metaballs.hh
        effects/metaballs/threshold_metaballs.cc
        effects/metaballs/additive_blobs.cc
        effects/metaballs/liquid_metaballs.cc
        effects/metaballs/metaballs_effect.cc
        effects/bump_effect.cc
        effects/rotozoom_effect.cc
        effects/rototunnel_effect.cc
        effects/environcube_effect.cc
        effects/attractors_effect.cc
        effects/gravitational_well_effect.cc
        effects/wavy_ribbon_effect.cc
        effects/multi_sprites_effect.cc
        effects/blinking_stars_effect.cc
        effects/dotmorph_effect.cc
        effects/moire_effect.cc
        effects/linedance_effect.cc
        effects/xor_patterns_effect.cc
        effects/water_reflection_effect.cc
        effects/bouncing_sphere3d_effect.cc
        effects/pixelate_effect.cc
        effects/stretch_scroll/copper_stretcher.hh
        effects/stretch_scroll/copper_stretcher.cc
        effects/stretch_scroll/stretchers.hh
        effects/stretch_scroll/strscr_stretcher.cc
        effects/stretch_scroll/effect4_stretcher.cc
        effects/stretch_scroll/stretch_scroll.cc
        effects/glenz_vector_effect.cc
        effects/texture_cube_effect.cc
        effects/fractal_landscape_effect.cc
        effects/waving_flag_effect.cc
        effects/dot_tunnel_effect.cc
        effects/mesh_distort_effect.cc
        effects/uv_deformations_effect.cc
        effects/variants_effect.hh
        effects/variants_effect.cc
        effects/text_mode/retrace_scroller.hh
        effects/text_mode/retrace_scroller.cc
        effects/text_mode/scrollers.hh
        effects/text_mode/thedraw_scroller.cc
        effects/text_mode/huge_scroller.cc
        effects/text_mode/smooth_scroller.cc
        effects/text_mode/glyph_sine_scroller.cc
        effects/text_mode/oldy_scroller.cc
        effects/text_mode/text_mode_scrollers.cc
        effects/shaded_solids/solids.hh
        effects/shaded_solids/solid_fills.hh
        effects/shaded_solids/solid_fills.cc
        effects/shaded_solids/polygoned_cube.cc
        effects/shaded_solids/shaded_cube.cc
        effects/shaded_solids/shaded_hexagon.cc
        effects/shaded_solids/holed_hexagon.cc
        effects/shaded_solids/polygoned_l4a.cc
        effects/shaded_solids/polygoned_objects.cc
        effects/shaded_solids/hidden_lines.cc
        effects/shaded_solids/gouraud_shaded_cube.cc
        effects/shaded_solids/hiddenlinecube.cc
        effects/shaded_solids/flatcube.cc
        effects/shaded_solids/flatshadedcube.cc
        effects/shaded_solids/gouraudcube.cc
        effects/shaded_solids/phongcube.cc
        effects/shaded_solids/shaded_solids_effect.cc
        effects/particles/particles.hh
        effects/particles/exploding_particles.cc
        effects/particles/particle_flows.cc
        effects/particles/particles_effect.cc
        effects/raycast_tunnel_effect.cc
        effects/chaos_zoom_effect.cc
        effects/palette_fades/palette_fades.hh
        effects/palette_fades/paltest.cc
        effects/palette_fades/xfade.cc
        effects/palette_fades/copper_fade_in.cc
        effects/palette_fades/picture_fade.cc
        effects/palette_fades/palette_fades_effect.cc
        effects/picture_scale/picture_scale.hh
        effects/picture_scale/scale.cc
        effects/picture_scale/logo_zoom.cc
        effects/picture_scale/logo_scaling.cc
        effects/picture_scale/picture_scale_effect.cc
        effects/floor_effect.cc
        effects/checkerboards_effect.cc
    )

    target_include_directories(neutrino_demoscene_launcher PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(neutrino_demoscene_launcher
        PUBLIC
        neutrino::neutrino
        neutrino::euler
    )
    target_compile_features(neutrino_demoscene_launcher PRIVATE cxx_std_20)

    # The HUD's font and the pictures the ported programs load (assets/ASSET_SOURCE.txt), in
    # the program.
    neutrino_embed_files(neutrino_demoscene_launcher
        FILES     assets/DejaVuSansMono.ttf
                  assets/BOTS.PCX
        NAMESPACE demoscene::assets
    )

    add_executable(neutrino_demo_demoscene main.cc)
    target_link_libraries(neutrino_demo_demoscene PRIVATE neutrino_demoscene_launcher)
    target_compile_features(neutrino_demo_demoscene PRIVATE cxx_std_20)

    if(NEUTRINO_NEUTRINO_BUILD_TESTS)
        add_subdirectory(tests)
    endif()
endif()
