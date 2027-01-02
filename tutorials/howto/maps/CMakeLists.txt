# How-to > Maps: its recipes, cards 31 to 37, in the order of the page.
add_library(neutrino_howto_maps OBJECT
    map_view.cc
    scrolling.cc
    minimap.cc
    fog_of_war.cc
    overlays.cc
    player_colours.cc
    coasts.cc)
target_link_libraries(neutrino_howto_maps PUBLIC neutrino_howto_map)
