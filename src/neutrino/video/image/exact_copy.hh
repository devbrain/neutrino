//
// Created by igor on 17/12/2026.
//

#pragma once

//
// Internal: an exact copy of an image, to blit from when the pixels must arrive as they are,
// or to keep.
//

#include <string>

#include <neutrino/video/image/image.hh>
#include <sdlpp/detail/expected.hh>

namespace neutrino::detail {
    /**
     * @brief A copy of @p img with the same format, pixels, palette (shared) and colour key,
     *        with no blending and no colour or alpha modulation, so a blit from it copies its
     *        pixels as they are: an index as that index, a colour with its alpha.
     *
     * Shaped as image::duplicate(), which it replaces where the pixels must stay exact.
     * duplicate() is SDL's surface conversion: it keeps the modulation, may turn blending on,
     * and refuses a palette whose colours are all white.
     *
     * Any format of whole pixel rows is copied: padded ones (XRGB8888) and the small indexed
     * ones (INDEX1, INDEX2, INDEX4) included.
     *
     * @return the copy; an error when @p img is empty, is not rows of whole pixels (a FourCC
     *         format), or its pixels cannot be read or the copy made.
     */
    [[nodiscard]] sdlpp::expected <image, std::string> exact_copy(const image& img);
}
