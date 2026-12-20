//
// Compile-time checks of the neutrino colour vocabulary: the aliases are the sdlpp types, the
// RGBA8888 packing texture::update() / lock() expect, the default and transparent alphas, and the
// explicit color <-> fcolor conversion. The behaviour of the colour members is sdlpp's, tested there.
//
#include <neutrino/video/color.hh>

#include <type_traits>

using namespace neutrino;

// The aliases are the sdlpp types themselves: no conversion at the sdlpp boundary.
static_assert(std::is_same_v <color, sdlpp::color>);
static_assert(std::is_same_v <fcolor, sdlpp::fcolor>);

// RGBA8888 packing, as texture::update() / lock() expect it.
static_assert(to_rgba32(color{0x12, 0x34, 0x56, 0x78}) == 0x12345678u);
static_assert(from_rgba32(0x12345678u) == color{0x12, 0x34, 0x56, 0x78});

static_assert(colors::transparent.a == 0);
static_assert(color{}.a == 255); // default: opaque black

// color <-> fcolor conversion is explicit.
static_assert(!std::is_convertible_v <fcolor, color>);
static_assert(!std::is_convertible_v <color, fcolor>);
