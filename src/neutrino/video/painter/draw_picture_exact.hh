//
// Created by igor on 28/12/2026.
//

#pragma once

#include <neutrino/geometry_types.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/color.hh>

namespace neutrino::detail {
    /**
     * @brief Draw @p picture stretched over @p dst as given, tinted by @p tint, whatever the
     *        pixel_snap policy: for pictures placed on the target's own pixels, as text drawn at
     *        the target's resolution is.
     *
     * An invalid address or an empty picture draws nothing. ENFORCE: a scene is current, no canvas
     * is bound (@p call names the public call in the refusal), the atlas is registered and the
     * index is in range.
     */
    void draw_picture_exact(const render_rect& dst, atlas_address picture, const color& tint, const char* call);
}
