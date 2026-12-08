//
// Created by igor on 07/12/2026.
//

#pragma once

/**
 * @file texture_loss_policy.hh
 * @brief What a lost GPU texture costs (painter.md §3.9, R54).
 */

#include <cstdint>

namespace neutrino {
    /**
     * @brief How the engine answers a render reset: SDL_EVENT_RENDER_DEVICE_RESET, after which
     *        every texture must be made again, or SDL_EVENT_RENDER_TARGETS_RESET, after which
     *        render targets have lost their contents. Set once, in application_config.
     *
     * Every texture is recreated in place and refilled by what its owner gave when making it:
     * an atlas by the producer given to register_atlas(), a fixed texture by the one given to
     * texture::from_image(), a target or streaming texture by its restorer
     * (texture::on_lost()). A streaming texture without a restorer stays empty: its owner
     * refills it every frame. A texture that cannot be refilled is lost, and a lost texture
     * ends the application: an orderly shutdown with an error that names the texture and
     * where it was made.
     */
    enum class texture_loss_policy : std::uint8_t {
        /// @brief Restore from producers and restorers; a texture without one is lost.
        producers,
        /// @brief As @c producers, but the engine keeps a CPU copy of every atlas and fixed
        ///        texture made without a producer, and restores it from that copy. A target
        ///        texture still needs its restorer, and a fixed texture made by
        ///        texture::adopt() is still lost: there is no image to copy.
        cpu_images,
        /// @brief Any render reset ends the application, producers or not.
        abend,
    };
}
