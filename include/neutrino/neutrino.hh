//
// Created by igor on 24/10/2026.
//

#pragma once

/**
 * @file neutrino.hh
 * @brief Umbrella header: the whole public engine surface in one include.
 *
 * A game needs only this header in every translation unit, plus <neutrino/entry_point.hh> in one.
 *
 * Deliberately NOT included:
 *   - <neutrino/entry_point.hh> (NEUTRINO_MAIN) -- it defines the program entry point, so it must
 *     be included by exactly one translation unit; pulling it in here would produce duplicate
 *     symbols in any game with more than one source file.
 *   - <neutrino/simplex/...> -- the simplified application layer; opt in explicitly.
 *   - <neutrino/ui/...> -- the UI, which a build may leave out (NEUTRINO_NEUTRINO_ENABLE_UI); opt in
 *     explicitly.
 *   - <neutrino/detail/...> and other internals -- not part of the public surface.
 */

// ---- core --------------------------------------------------------------------------------------
#include <neutrino/application.hh>
#include <neutrino/coordinates.hh>
#include <neutrino/durations.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/builtin_transitions.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/program_folder.hh>
#include <neutrino/random.hh>
#include <neutrino/user_storage.hh>
#include <neutrino/window.hh>

// ---- fs ----------------------------------------------------------------------------------------
#include <neutrino/fs/directory_source.hh>
#include <neutrino/fs/directory.hh>
#include <neutrino/fs/file.hh>
#include <neutrino/fs/file_stream.hh>
#include <neutrino/fs/name_pattern.hh>

// ---- input -------------------------------------------------------------------------------------
#include <neutrino/input/input.hh>

// ---- video -------------------------------------------------------------------------------------
#include <neutrino/video/color.hh>
#include <neutrino/video/blend_mode.hh>
#include <neutrino/video/flip_mode.hh>
#include <neutrino/video/alpha_mode.hh>
#include <neutrino/video/line_style.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/texture.hh>
#include <neutrino/video/canvas.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>
#include <neutrino/video/sprite.hh>
#include <neutrino/video/world.hh>

// ---- world (tile maps) -------------------------------------------------------------------------
#include <neutrino/world/world.hh>
#include <neutrino/world/tmx_loader.hh>

// ---- physics -----------------------------------------------------------------------------------
#include <neutrino/physics/physics.hh>

// ---- audio -------------------------------------------------------------------------------------
#include <neutrino/audio/audio.hh>


