# The map Maps and Selection and overlays draw (map.hh): its terrain, generated, its pictures
# (the tutorials' assets, terrain.png) and the tiles a camera shows. A static library: the
# recipes that draw the map name what they use of it.
add_library(neutrino_howto_map STATIC map.cc)
target_include_directories(neutrino_howto_map PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(neutrino_howto_map PUBLIC neutrino::neutrino)
target_compile_features(neutrino_howto_map PRIVATE cxx_std_20)
