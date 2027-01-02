//
// Created by igor on 26/10/2026.
//

#pragma once

/**
 * @file image.hh
 * @brief The engine's CPU-side image vocabulary: @ref neutrino::image "image" and
 *        @ref neutrino::pixel_format "pixel_format".
 *
 * Engine-owned NAMES for sdlpp's surface types: aliases, so an image passes to
 * sdlpp unchanged. An image is decoded pixels in system memory -- what image_loader.hh returns and
 * what sprite atlases are built from; it becomes a GPU texture when its atlas is uploaded
 * (atlas::create) or through texture::from_image().
 */
#include <filesystem>
#include <string>
#include <failsafe/enforce.hh>

#include <neutrino/neutrino_export.h>
#include <sdlpp/video/surface.hh>
#include <sdlpp/video/pixels.hh>

namespace neutrino {
    /// @brief Decoded pixels in system memory (an SDL surface).
    using image = sdlpp::surface;                    // sdlpp-ok
    /// @brief A pixel layout: @c pixel_format::RGBA8888, ...
    using pixel_format = sdlpp::pixel_format_enum;   // sdlpp-ok

    /**
     * @brief Write @p img to @p pth as a BMP file -- e.g. a screenshot().
     * @throws std::runtime_error carrying the error if the file cannot be written.
     */
    inline void save_bmp(const image& img, const std::filesystem::path& pth) {
        // SDL takes UTF-8 file names; string() is the native narrow encoding, on Windows not always UTF-8
        const std::u8string name = pth.u8string();
        auto v = sdlpp::save_bmp(img, std::string(name.begin(), name.end())); // sdlpp-ok: implementation
        if (!v) {
            THROW_RUNTIME(v.error());
        }
    }

    /**
     * @brief An independent copy of @p img: the same size, format and pixels, a palette of its
     *        own with the same colours, and the same colour key, blend mode and colour and alpha
     *        modulation.
     *
     * An image is move-only; this is how a game keeps one and hands another on, such as a
     * screenshot kept in memory for a texture's producer. Changing either image afterwards,
     * its pixels or its palette, leaves the other as it was. Any format of whole pixel rows is
     * copied: padded ones (RGB888, which is XRGB8888) and the small indexed ones (INDEX1,
     * INDEX2, INDEX4) included.
     *
     * @throws std::runtime_error when @p img is empty, is not rows of whole pixels (a FourCC
     *         format), or its pixels cannot be read or the copy made.
     */
    [[nodiscard]] NEUTRINO_EXPORT image copy_image(const image& img);
}
