//
// Created by igor on 10/12/2026.
//

#pragma once

/**
 * @file engine_types.hh
 * @brief The engine's types in lib_nuklearpp's calls: fonts, images and
 *        handles through lib_nuklearpp's conversion concepts, and the coordinates that are no
 *        UI coordinates kept out of its geometry concepts.
 *
 * lib_nuklearpp's field concepts already take `point`, `dim`, `rect`, `render_pos`,
 * `render_rect` and `color`. What their fields cannot say is said here, by conversions found by
 * argument-dependent lookup:
 * - a `font`, a `font_id`, or a `ui_font` (a font with its layout params), is a font wherever
 *   lib_nuklearpp takes one (`nkx::font_like`): `nkx_font_scope(ui, m_title_font)`, an
 *   `nkx::canvas` text's `.font`, a menu's `.font`; a temporary `font` is not, being gone before it is drawn;
 * - an `atlas_address` is an image (`nkx::image_like`): `nkx::image(ui, coin)`, a button's icon,
 *   a style's background; so is a layer of the scene (`layer_id`), drawn as it is when the frame
 *   is drawn; picture_part() and nine_slice() make a part of a picture and a nine-slice;
 * - a handle (`font_id`, `atlas_id`, `sprite_sheet_id`, ...) is an id (`nkx::id_like`).
 *
 * World and window positions are no UI coordinates: passing a `world_pos`, `world_delta`,
 * `world_velocity` or `window_pos` where lib_nuklearpp takes a point does not compile.
 *
 * @code
 * nkx_font_scope(ui, ui_font{m_title_font, {.scale = 2}}) {
 *     nkx::label(ui, "Gold");
 * }
 * if (nkx::button(ui, m_coin, "Buy")) buy();
 * nkx::image(ui, m_minimap_layer);
 * @endcode
 */

#include <cstdint>

#include <nuklearpp/font.hh>
#include <nuklearpp/geometry.hh>
#include <nuklearpp/id.hh>
#include <nuklearpp/image_ref.hh>

#include <neutrino/neutrino_export.h>
#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/detail/generic_handle.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/painter/layer_id.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>

/// @cond
// lib_nuklearpp's traits, not the engine's API: the reference leaves them out.
namespace nkx {
    // World and window space are no UI coordinates.
    template<>
    inline constexpr bool disable_geometry<neutrino::world_pos> = true;
    template<>
    inline constexpr bool disable_geometry<neutrino::world_delta> = true;
    template<>
    inline constexpr bool disable_geometry<neutrino::world_velocity> = true;
    template<>
    inline constexpr bool disable_geometry<neutrino::window_pos> = true;
}
/// @endcond

namespace neutrino {
    /**
     * @brief A font with the params that change how wide its text is: what the UI measures
     *        and draws its text with.
     *
     * `ui_font{m_title_font, {.scale = 2}}`; a @ref font or a `font_id` converts to one with the
     * default params, so each goes wherever lib_nuklearpp takes a font. A temporary font does
     * not: it would be unregistered before its text is drawn. Of the params, @c scale,
     * @c letter_spacing and @c tab_width count; the colour and the alignment do not: Nuklear's
     * styles colour the text, and its widgets place it. The UI scale is applied when the frame
     * is drawn, on top of @c scale.
     */
    struct ui_font {
        /// @brief @p f with @p p.
        ui_font(font_id f, const text_params& p = {}) // NOLINT(google-explicit-constructor)
            : font(f), params(p) {
        }

        /// @brief @p f with @p p; @p f must stay while the UI uses it, as its id must.
        ui_font(const neutrino::font& f, const text_params& p = {}) // NOLINT(google-explicit-constructor)
            : font(f), params(p) {
        }

        /// Deleted: a temporary font is unregistered before its text is drawn; pass one that stays.
        ui_font(const neutrino::font&& f, const text_params& p = {}) = delete;

        font_id font;
        text_params params;
    };

    /**
     * @brief The UI's font for @p f: lib_nuklearpp's conversion, found by argument-dependent
     *        lookup, that makes a ui_font a font wherever it takes one.
     *
     * An application-wide table keeps one Nuklear font per font and params that count, made
     * the first time it is asked for and kept until the application ends; its widths are
     * measure()'s. @throws (ENFORCE) for a font that is not registered, or a scale that is
     * not finite and positive.
     */
    [[nodiscard]] NEUTRINO_EXPORT nkx::font_ref to_nk_font(const ui_font& f);

    /// @brief to_nk_font(ui_font{f}): a font is a font wherever lib_nuklearpp takes one.
    [[nodiscard]] NEUTRINO_EXPORT nkx::font_ref to_nk_font(const font& f);

    /// Deleted: a temporary font is unregistered before its text is drawn, so lib_nuklearpp
    /// refuses one (nkx::font_ref), as it refuses any temporary font of its own.
    nkx::font_ref to_nk_font(const font&& f) = delete;

    /**
     * @brief Picture @p picture as an image wherever lib_nuklearpp takes one: its conversion,
     *        found by argument-dependent lookup.
     *
     * An application-wide table gives each address a small id the first time it is used, and
     * the same id every time after; the image carries that id, the picture's size and the
     * whole picture as its region. The address stays good while its atlas is registered, also
     * across a device reset, so an image kept in a style or theme stays valid.
     * @throws (ENFORCE) for an atlas that is not registered or a picture it does not have.
     */
    [[nodiscard]] NEUTRINO_EXPORT struct nk_image to_nk_image(const atlas_address& picture);

    /**
     * @brief Layer @p layer of the scene whose UI is being built, as an image, drawn as the
     *        layer is when the UI's frame is drawn: a minimap kept on an on-demand layer.
     *
     * Its size is the layer's: its own, or the target's for a layer that mirrors it. A layer
     * with nothing to show draws nothing.
     * @throws (ENFORCE) outside the build of a UI (a view's build, WITH_UI), or for a layer
     *         that is not the scene's.
     */
    [[nodiscard]] NEUTRINO_EXPORT struct nk_image to_nk_image(const layer_id& layer);

    /**
     * @brief The part @p part of picture @p picture, in its pixels, as an image: stretched over
     *        the rectangle it is drawn in, as the whole picture is.
     * @throws (ENFORCE) as to_nk_image(), or for a part that is empty or not inside the
     *         picture.
     */
    [[nodiscard]] NEUTRINO_EXPORT struct nk_image picture_part(const atlas_address& picture, const rect& part);

    /**
     * @brief Picture @p picture as a nine-slice with @p borders, in its pixels: the corners kept,
     *        the edges stretched along, the centre both ways; for a style's background.
     * @throws (ENFORCE) as to_nk_image(), or for borders that are negative or do not fit in
     *         the picture.
     */
    [[nodiscard]] NEUTRINO_EXPORT nk_nine_slice nine_slice(const atlas_address& picture, insets borders);
}

namespace neutrino::detail::handles {
    // A font_id, an atlas_id and every other handle is a generic_handle of this namespace:
    // argument-dependent lookup finds their conversions here.

    /// @brief to_nk_font(ui_font{f}): a font_id is a font wherever lib_nuklearpp takes one.
    [[nodiscard]] NEUTRINO_EXPORT nkx::font_ref to_nk_font(const generic_handle <font_id_tag>& f);

    /**
     * @brief A handle as a widget's id (lib_nuklearpp's conversion): its value, as an integer
     *        key is. Handles of two kinds with the same value are the same id, as two equal
     *        integers are: a window naming its widgets by both puts one kind in an id scope.
     */
    template<typename Tag>
    [[nodiscard]] nkx::id to_nk_id(const generic_handle <Tag>& handle) noexcept {
        return nkx::id(id_access::value(handle));
    }
}
