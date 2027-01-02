# How-to > Selection and overlays: its recipes, cards 41 to 47, in the order of the page.
add_library(neutrino_howto_selection_and_overlays OBJECT
    hover.cc
    pulsing_selection.cc
    marching_ants.cc
    drag_select.cc
    movement_path.cc
    movement_range.cc
    debug_overlay.cc)
target_link_libraries(neutrino_howto_selection_and_overlays PUBLIC neutrino_howto_map)
