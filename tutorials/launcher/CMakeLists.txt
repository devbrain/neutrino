# The launcher the tutorial series share: a card for each program of a series, drawn with the UI.
# Each series links it to its programs' object library and makes its own launcher of it, with
# the series' names. A static library: every series' program names the launcher and the
# registration, so its objects are linked in.
add_library(neutrino_tutorials_launcher STATIC launcher.cc)
target_include_directories(neutrino_tutorials_launcher PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(neutrino_tutorials_launcher PUBLIC neutrino::neutrino)
target_compile_features(neutrino_tutorials_launcher PRIVATE cxx_std_20)
