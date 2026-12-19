//
// Umbrella header: the whole of video/painter/ in one include.
//

#pragma once

/**
 * @file painter.hh
 * @brief The painter: its state and camera, the draw calls (primitives, textures, atlas pictures, triangles) and a scene's layers and compositor.
 */

#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/draw_geometry.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/mesh_effects.hh>
#include <neutrino/video/painter/layer_id.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/layer_settings.hh>
#include <neutrino/video/painter/layer_style.hh>
#include <neutrino/video/painter/composition.hh>
