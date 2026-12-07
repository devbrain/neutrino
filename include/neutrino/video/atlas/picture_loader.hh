//
// Created by igor on 04/12/2026.
//

#pragma once

/**
 * @file picture_loader.hh
 * @brief One image straight to a drawable picture: decode, pack into a one-picture atlas, upload.
 *
 * The atlas counterpart of @ref image_loader.hh: load_image() gives CPU pixels, load_picture()
 * gives a picture ready for draw_picture().
 */

#include <cstdint>
#include <filesystem>
#include <source_location>
#include <span>

#include <neutrino/neutrino_export.h>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/texture_atlas.hh>
#include <neutrino/video/texture/texture.hh>

namespace neutrino {
    /**
     * @brief Load one image file as the only picture of a new atlas, ready to draw.
     *
     * Shorthand for `register_atlas(build_atlas(load_image(path)), format, filter)`, returning
     * the picture rather than the atlas: draw it with draw_picture(); its atlas is `.atlas`, for
     * picture_size() and unregister_atlas(). Like every registered atlas it stays until it is
     * unregistered. Each call uploads anew: nothing is cached by path.
     *
     * After a render device reset the file is read again (painter.md §3.9); if it is gone or
     * changed size by then, the picture is lost, which ends the application.
     *
     * @param path Image file; the format is detected as by @ref load_image.
     * @param format Requested upload format, as for @ref register_atlas.
     * @param filter How the picture is sampled when drawn at a different size; linear by
     *        default, as for every atlas. Pass texture_filter::nearest for pixel art.
     * @param where Names the call in the message of a lost picture.
     * @return Picture 0 of the new atlas.
     * @throws std::runtime_error when the file cannot be opened or decoded.
     * @pre An application must be initialized.
     * @note Fails ENFORCE when the image is larger than the renderer's maximum texture size.
     */
    [[nodiscard]] NEUTRINO_EXPORT atlas_address load_picture(
        const std::filesystem::path& path,
        atlas_texture_format format = atlas_texture_format::automatic,
        texture_filter filter = texture_filter::linear,
        std::source_location where = std::source_location::current());

    /**
     * @brief Load one encoded image in memory as the only picture of a new atlas, ready to draw.
     *
     * The in-memory form of load_picture(const std::filesystem::path&, atlas_texture_format,
     * texture_filter), for embedded assets and bytes read from an archive; the format is
     * sniffed from the bytes as by @ref load_image. A copy of the bytes is kept to decode them
     * again after a render device reset, unless the application runs with
     * texture_loss_policy::abend.
     *
     * @throws std::runtime_error when the bytes cannot be decoded.
     */
    [[nodiscard]] NEUTRINO_EXPORT atlas_address load_picture(
        std::span <const std::uint8_t> bytes,
        atlas_texture_format format = atlas_texture_format::automatic,
        texture_filter filter = texture_filter::linear,
        std::source_location where = std::source_location::current());
}
