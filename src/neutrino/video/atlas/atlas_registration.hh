//
// Created by igor on 17/12/2026.
//

#pragma once

// Uploading and releasing atlases by id, inside the library (sprite_layer_plan.md S1): games
// hold an atlas, which uploads with register_atlas() and releases itself; fonts and the old
// sprite layer keep their atlases by id.

#include <source_location>

#include <neutrino/video/atlas/atlas.hh>

namespace neutrino {
    /// Upload @p pictures; the parameters are atlas::create's. Returns @ref image_atlas::id.
    atlas_id register_atlas(image_atlas&& pictures,
                            atlas_texture_format format = atlas_texture_format::automatic,
                            texture_filter filter = texture_filter::linear,
                            atlas_producer producer = {},
                            std::source_location where = std::source_location::current());

    /// Release an uploaded atlas. Invalid or already released ids, and any id once the
    /// application is torn down, are ignored. ENFORCE: no registered sprite sheet uses it.
    void unregister_atlas(atlas_id atlas);
}
