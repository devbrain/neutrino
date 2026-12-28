# The gallery's tests, run headless: every effect opens, runs and goes back to the cards on
# Escape, every card's text has glyphs, the cards with several programs' effects cycle them, and
# the text-mode screen, variants_effect and the scrollers' base do what they say. They link the
# gallery's object library, as the demo does.
set(CMAKE_FOLDER "Tests")

add_executable(neutrino_demoscene_tests test_main.cc test_demoscene.cc)
target_link_libraries(neutrino_demoscene_tests PRIVATE neutrino_demoscene_launcher doctest::doctest)
target_compile_features(neutrino_demoscene_tests PRIVATE cxx_std_20)
add_test(NAME neutrino_demoscene_tests COMMAND neutrino_demoscene_tests)
set_tests_properties(neutrino_demoscene_tests PROPERTIES TIMEOUT 300)
