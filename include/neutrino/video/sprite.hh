//
// Created by igor on 05/07/2026.
//

#pragma once

/**
 * @file sprite.hh
 * @brief Public entry point for the sprite system: aggregates the game-facing sprite
 *        headers and declares the appearance/animation builder functions.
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
 * The tile renderer still draws with the older layer below: sheets of **visuals**, timed
 * **animations** and **states** advanced off a shared clock. The maps milestone (RM11)
 * replaces it.
 *
 * # Vocabulary
 *
 * - **image_atlas** -- an indexed list of pictures packed into CPU pages (`build_atlas`).
 * - **atlas_id** -- names an atlas; `atlas::create` consumes and uploads it under that id.
 * - **sprite** (@ref sprite_id) -- pictures and their durations, drawn at a frame index
 *   (sprite_layer_plan.md S6–S9).
 * - **sprite_instance** -- a sprite playing: its id and a playhead, drawn at its current
 *   frame (sprite_layer_plan.md S10–S14).
 * - **sprite_visual** -- one static frame: (a sub-rect of) an atlas picture plus a pivot/origin.
 *   Addressed within a sheet by @ref sprite_visual_id, or globally by @ref sprite_visual_ref
 *   (sheet + visual).
 * - **sprite_sheet** (@ref sprite_sheet_id) -- named/indexed visuals over one atlas.
 * - **sprite_appearance** -- a visual + flip + visibility: *what* to draw, statically.
 * - **sprite_animation** (@ref sprite_animation_id) -- a sequence of timed appearances.
 * - **sprite_state** (@ref sprite_state_id) -- a runtime playhead: a fixed appearance, or a
 *   cursor advancing through an animation off the shared clock.
 *
 * # Theory of operation of the older layer
 *
 * **Two representations.** Plain values (`image_atlas`, `sprite_animation`,
 * `sprite_appearance`) are what you build. `register_*` turns each into an opaque **id**
 * owned by an internal, application-scoped *sprite manager*; an id is invalid before the app
 * is initialized and after you `unregister_*` it. Ids never expose backend details -- treat
 * them as value handles.
 *
 * **The animation clock is automatic.** The application update loop advances every
 * `sprite_state` each frame, so drawing a state resolves the current frame for you -- you
 * never tick states by hand. `switch_sprite_animation` changes clips only when different,
 * starting the new one from its beginning; `restart_sprite_animation` always restarts (for
 * one-shots).
 *
 * **Ownership.** Ids are yours to `unregister_*`. A @c render_bundle owns a built set of ids
 * and releases them in dependency order (states -> animations -> sheets -> atlases) on
 * destruction.
 *
 * # Recipes
 *
 * A static sprite:
 * @code{.cpp}
 * sprite_sheet_id sheet = register_sprite_sheet(std::move(cpu_atlas)); // upload + one visual per picture
 * sprite_visual_ref hero = visual_ref(sheet, 0);
 * draw_sprite(pos, hero);                                   // <neutrino/video/sprite/draw_sprite.hh>
 * @endcode
 *
 * A looping animation with a runtime state:
 * @code{.cpp}
 * sprite_sheet_id sheet = register_sprite_sheet(std::move(cpu_atlas));
 * sprite_animation_id walk = register_sprite_animation(
 *     make_sprite_animation(sheet, {0, 1, 2, 3}, sprite_animation_duration{100.0f}));
 * sprite_state_id st = create_sprite_state(walk);
 * // per frame (the app update loop advances st):
 * draw_sprite(pos, st);
 * // on teardown:
 * unregister_sprite_state(st);
 * @endcode
 *
 * Actors in a tile world are drawn by the game at a @c world_pos, through the scene's camera
 * (`<neutrino/video/painter/camera.hh>`), after the map; their order is the game's: declared
 * layers, call order and its own sort (painter.md §2.20).
 *
 * # What this header pulls in
 *
 * The game-facing sprite headers (sprites and instances, sheets, runtime state) plus the
 * builder functions below. Low-level plumbing -- @c render_bundle, @c image_identity -- is
 * intentionally left out; engine internals include those directly to keep incremental builds
 * tight.
 */

#include <cstddef>
#include <initializer_list>
#include <string_view>

#include <neutrino/neutrino_export.h>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/sprite/sprite_animation.hh>
#include <neutrino/video/sprite/sprite_appearance.hh>
#include <neutrino/video/sprite/sprite_sheet.hh>
#include <neutrino/video/sprite/sprite_state.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>
#include <neutrino/video/atlas/atlas.hh>

namespace neutrino {
    /**
     * @brief Required registered visual lookup by sheet-local name.
     *
     * This is the hard-fail counterpart to @ref find_visual_ref. Missing names are
     * treated as asset/configuration errors.
     *
     * @pre @p sheet must identify a registered sheet.
     * @pre @p name must be bound in that sheet.
     */
    NEUTRINO_EXPORT sprite_visual_ref visual_ref(sprite_sheet_id sheet, std::string_view name);

    /**
     * @brief Build a render appearance from a registered visual reference.
     */
    NEUTRINO_EXPORT sprite_appearance make_sprite_appearance(
        sprite_visual_ref visual,
        flip_mode flip = flip_mode::none,
        bool visible = true);

    /**
     * @brief Build a render appearance from a registered sheet visual index.
     *
     * @pre @p sheet must identify a registered sheet and @p index must be in range.
     */
    NEUTRINO_EXPORT sprite_appearance make_sprite_appearance(
        sprite_sheet_id sheet,
        std::size_t index,
        flip_mode flip = flip_mode::none,
        bool visible = true);

    /**
     * @brief Build a render appearance from a registered sheet visual name.
     *
     * @pre @p sheet must identify a registered sheet and @p name must be bound.
     */
    NEUTRINO_EXPORT sprite_appearance make_sprite_appearance(
        sprite_sheet_id sheet,
        std::string_view name,
        flip_mode flip = flip_mode::none,
        bool visible = true);

    /**
     * @brief Build one timed animation frame from an appearance.
     *
     * @pre @p duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation_frame make_sprite_animation_frame(
        sprite_appearance appearance,
        sprite_animation_duration duration);

    /**
     * @brief Build an animation from variable-duration frames.
     *
     * @pre @p frames must not be empty.
     * @pre Every frame duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation make_sprite_animation(
        std::initializer_list <sprite_animation_frame> frames,
        bool loop = true);

    /**
     * @brief Build an animation from appearances with one constant frame duration.
     *
     * @pre @p appearances must not be empty.
     * @pre @p frame_duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation make_sprite_animation(
        std::initializer_list <sprite_appearance> appearances,
        sprite_animation_duration frame_duration,
        bool loop = true);

    /**
     * @brief Build an animation from registered sheet visual indexes.
     *
     * Every selected visual uses the same duration and flip flags.
     *
     * @pre @p indexes must not be empty.
     * @pre Every index must be in range for @p sheet.
     * @pre @p frame_duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation make_sprite_animation(
        sprite_sheet_id sheet,
        std::initializer_list <std::size_t> indexes,
        sprite_animation_duration frame_duration,
        bool loop = true,
        flip_mode flip = flip_mode::none);

    /**
     * @brief Build an animation from registered sheet visual names.
     *
     * Every selected visual uses the same duration and flip flags.
     *
     * @pre @p names must not be empty.
     * @pre Every name must be bound in @p sheet.
     * @pre @p frame_duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation make_sprite_animation(
        sprite_sheet_id sheet,
        std::initializer_list <std::string_view> names,
        sprite_animation_duration frame_duration,
        bool loop = true,
        flip_mode flip = flip_mode::none);

    /**
     * @brief Build an animation from a contiguous range of sheet visual indexes.
     *
     * The selected indexes are [first_index, first_index + count).
     *
     * @pre @p count must be positive.
     * @pre Every selected index must be in range for @p sheet.
     * @pre @p frame_duration must be positive.
     */
    NEUTRINO_EXPORT sprite_animation make_sprite_animation_range(
        sprite_sheet_id sheet,
        std::size_t first_index,
        std::size_t count,
        sprite_animation_duration frame_duration,
        bool loop = true,
        flip_mode flip = flip_mode::none);
}
