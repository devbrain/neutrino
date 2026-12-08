//
// The KE application's SDL callbacks, for the tests (main.cc has the same for the game).
//
#define SDL_MAIN_HANDLED
#include <neutrino/entry_point.hh>
#undef main

#include <ke/krypton_egg.hh>

NEUTRINO_MAIN(krypton_egg)
