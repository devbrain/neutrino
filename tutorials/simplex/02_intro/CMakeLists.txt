add_executable(simplex_intro
        intro.cc
)

target_link_libraries(simplex_intro
        PRIVATE
        neutrino::neutrino
)

target_compile_features(simplex_intro PRIVATE cxx_std_20)
