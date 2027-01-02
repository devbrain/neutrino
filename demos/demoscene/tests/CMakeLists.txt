# The gallery's tests, run headless: every effect opens, runs and goes back to the cards on
# Escape, every card's text has glyphs and fits, every program names its source file, each
# card's variants cycle and its ports draw what their programs drew, and the libraries the
# ports share do what the originals did. A file a card under
# effects/ and a library under lib/, the helpers they share in harness.hh. They link the gallery's
# object library, as the demo does.
set(CMAKE_FOLDER "Tests")

add_executable(neutrino_demoscene_tests
        test_main.cc
        harness.cc
        test_launcher.cc
        lib/test_aardvark_picture.cc
        lib/test_backdrops.cc
        lib/test_byte_angle_3d.cc
        lib/test_canvas_effect.cc
        lib/test_circles.cc
        lib/test_cp437.cc
        lib/test_copper_list.cc
        lib/test_depth_sort.cc
        lib/test_draw_picture.cc
        lib/test_effect_base.cc
        lib/test_explorer_logo_small.cc
        lib/test_fire_blur.cc
        lib/test_fixed16.cc
        lib/test_fixed_point_object.cc
        lib/test_gfx_fx2_pictures.cc
        lib/test_glibc_random.cc
        lib/test_keys.cc
        lib/test_lines.cc
        lib/test_mapped_span_filler.cc
        lib/test_median_cut.cc
        lib/test_millisecond_timeline.cc
        lib/test_obj_model.cc
        lib/test_offset_list.cc
        lib/test_orbit.cc
        lib/test_palette.cc
        lib/test_pascal_constants.cc
        lib/test_pascal_program.cc
        lib/test_picture.cc
        lib/test_pixel_passes.cc
        lib/test_pixels.cc
        lib/test_polygon_fills.cc
        lib/test_quad_filler.cc
        lib/test_retrace_clock.cc
        lib/test_rom_glyphs.cc
        lib/test_screen.cc
        lib/test_screen_effect.cc
        lib/test_scroll.cc
        lib/test_scroll_text.cc
        lib/test_sine_table.cc
        lib/test_spin.cc
        lib/test_surfaces.cc
        lib/test_text_mode_canvas.cc
        lib/test_texture_maps.cc
        lib/test_themes.cc
        lib/test_turbo_pascal.cc
        lib/test_turbo_pascal_real.cc
        lib/test_variants_effect.cc
        lib/test_vectball_files.cc
        lib/test_view3d.cc
        lib/test_x86_conversion.cc
        lib/test_xsharp_color.cc
        lib/test_xsharp_object.cc
        lib/test_xsharp_polygons.cc
        effects/test_blinking_stars.cc
        effects/test_bobs.cc
        effects/test_bounce.cc
        effects/test_chaos_zoom.cc
        effects/test_checkerboards.cc
        effects/test_copper.cc
        effects/test_dos_fonts.cc
        effects/test_dot_flag.cc
        effects/test_dragonball.cc
        effects/test_dwitter.cc
        effects/test_dypp.cc
        effects/test_environment_map.cc
        effects/test_field_lines.cc
        effects/test_fire.cc
        effects/test_floor.cc
        effects/test_glass.cc
        effects/test_glenz.cc
        effects/test_julia.cc
        effects/test_lens.cc
        effects/test_line_dance.cc
        effects/test_lissajous.cc
        effects/test_mask.cc
        effects/test_metaballs.cc
        effects/test_moire.cc
        effects/test_palette_fades.cc
        effects/test_particles.cc
        effects/test_picture_scale.cc
        effects/test_plasma.cc
        effects/test_raycast_tunnel.cc
        effects/test_rotozoom.cc
        effects/test_rubber_vector.cc
        effects/test_shaded_solids.cc
        effects/test_spiral_twister.cc
        effects/test_sprites.cc
        effects/test_stars.cc
        effects/test_star_wars_scroller.cc
        effects/test_stretch_scroll.cc
        effects/test_text_mode.cc
        effects/test_texture_cube.cc
        effects/test_tunnel.cc
        effects/test_vectorballs.cc
        effects/test_wormhole.cc
)
target_link_libraries(neutrino_demoscene_tests PRIVATE neutrino_demoscene_launcher doctest::doctest)
# The effects' source files the status bar names are looked for here.
get_filename_component(demoscene_directory "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
set_source_files_properties(harness.cc PROPERTIES
    COMPILE_DEFINITIONS "DEMOSCENE_SOURCE_DIR=\"${demoscene_directory}\"")
target_compile_features(neutrino_demoscene_tests PRIVATE cxx_std_20)
add_test(NAME neutrino_demoscene_tests COMMAND neutrino_demoscene_tests)
set_tests_properties(neutrino_demoscene_tests PROPERTIES TIMEOUT 900)
