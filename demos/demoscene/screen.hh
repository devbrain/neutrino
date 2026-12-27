#pragma once

// The screen every effect draws on: VGA mode 13h, 320x200 pixels in 256 colours, an
// indexed canvas of the engine shown over the window with present().

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/with_blocks.hh>

namespace demoscene {

inline constexpr int screen_width = 320;
inline constexpr int screen_height = 200;
inline constexpr int screen_pixel_count = screen_width * screen_height;
inline constexpr neutrino::dim screen_size{screen_width, screen_height};

} // namespace demoscene
