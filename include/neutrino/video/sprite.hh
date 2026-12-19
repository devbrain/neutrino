//
// Created by igor on 05/07/2026.
//

#pragma once

/**
 * @file sprite.hh
 * @brief Public entry point for the sprite system: aggregates the game-facing sprite headers.
 *
 * # The sprite system
 *
 * A **sprite** (@ref sprite_id) is pictures of uploaded atlases and how long each is shown,
 * owned as an atlas is (`<neutrino/video/sprite/sprite.hh>`); a **sprite_instance** is a
 * sprite playing, a copyable value the game advances
 * (`<neutrino/video/sprite/sprite_instance.hh>`). Both are drawn by @c draw_sprite
 * (`<neutrino/video/sprite/draw_sprite.hh>`), which takes the position: the sprite system
 * stores none.
 *
 * # Vocabulary
 *
 * - **image_atlas** -- an indexed list of pictures packed into CPU pages (`build_atlas`).
 * - **atlas_id** -- names an atlas; `atlas::create` consumes and uploads it under that id.
 * - **sprite** (@ref sprite_id) -- pictures and their durations, drawn at a frame index
 *   (sprite_layer_plan.md S6–S9).
 * - **sprite_instance** -- a sprite playing: its id and a playhead, drawn at its current
 *   frame (sprite_layer_plan.md S10–S14).
 *
 * Actors in a tile world are drawn by the game at a @c world_pos, through the scene's camera
 * (`<neutrino/video/painter/camera.hh>`), after the map; their order is the game's: declared
 * layers, call order and its own sort (painter.md §2.20).
 */

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
