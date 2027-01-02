# The How-to recipes: each recipe of the website's How-to pages is a program here, a file each, in
# a directory per page (hud_and_text is How-to > HUD and text). They run in their launcher,
# neutrino_howto, a card for each recipe; the page's snippets are excerpts of the files. A page's
# recipes are an object library of their own, neutrino_howto_<page>, which its test program links
# (test/tutorials/howto): an object library's objects all go into the programs that link it, so
# each recipe's card registers itself there.
if(NEUTRINO_NEUTRINO_ENABLE_UI)
    # The pages, in the order of the How-to section: a recipe's number is its page's place, then
    # its place on the page (13 is the third recipe of HUD and text).
    set(neutrino_howto_pages
        hud_and_text
        panels_and_menus
        maps
        selection_and_overlays
        effects
        screens_and_transitions)

    # The map Maps and Selection and overlays draw: its terrain, its pictures and its culling.
    add_subdirectory(common)

    set(neutrino_howto_libraries)
    foreach(page IN LISTS neutrino_howto_pages)
        add_subdirectory(${page})
        # The launcher, howto_launcher.hh, for the page's test.
        target_include_directories(neutrino_howto_${page} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/launcher)
        target_link_libraries(neutrino_howto_${page} PUBLIC neutrino_tutorials_launcher)
        target_compile_features(neutrino_howto_${page} PRIVATE cxx_std_20)
        list(APPEND neutrino_howto_libraries neutrino_howto_${page})
    endforeach()

    add_executable(neutrino_howto launcher/main.cc)
    target_link_libraries(neutrino_howto PRIVATE ${neutrino_howto_libraries})
    target_compile_features(neutrino_howto PRIVATE cxx_std_20)
    add_dependencies(neutrino_howto neutrino_tutorials_assets)
endif()
