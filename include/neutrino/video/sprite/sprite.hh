//
// Created by igor on 18/12/2026.
//

#pragma once

/**
 * @file sprite.hh
 * @brief @ref neutrino::sprite "sprite": images and their timing, owned as a
 *        @ref neutrino::font "font" or an @ref neutrino::atlas "atlas" is, and the queries on it.
 */

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <neutrino/neutrino_export.h>
#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/detail/generic_handle.hh>
#include <neutrino/video/atlas/image_atlas.hh>

namespace neutrino {
    namespace detail::handles {
        struct sprite_id_tag;
    }

    /**
     * @brief The id of a @ref neutrino::sprite "sprite": what draw_sprite() and the queries take. A
     *        sprite converts to it, and it is good while that sprite is.
     */
    using sprite_id = detail::handles::generic_handle <detail::handles::sprite_id_tag>;

    /// @brief What a sprite does after its last frame.
    enum class sprite_loop : std::uint8_t {
        loop, ///< starts again from its first frame; it never finishes
        once  ///< stays on its last frame, finished
    };

    /// @brief One frame of a sprite: an image, and how long it is shown.
    struct sprite_frame {
        atlas_address image;   ///< a picture of an uploaded atlas, in any atlas, on any page
        sim_duration duration; ///< finite and positive: `80ms`, `4s / 70.0f` (four ticks at 70 Hz)
    };

    /**
     * @brief A sprite: frames, each an image and a duration, and what it does after the last.
     *        Move-only, as a @ref font is: the sprite is unregistered when it goes, and one that
     *        goes after the application is torn down has nothing left to unregister.
     *
     * @code{.cpp}
     * sprite coin = sprite::create(sheet.address(4), 6, 80ms, sprite_loop::loop);
     * sprite flag = sprite::create(sheet.address(9));     // a still
     * draw_sprite(point{10, 10}, coin, 2);                // frame 2, as draw_picture draws its image
     * @endcode
     *
     * A sprite holds the addresses of its images, not the images: it owns no GPU resource, and
     * its images are looked up at each draw. Drawing or querying a frame whose atlas went fails
     * ENFORCE, as drawing a picture of it does.
     *
     * Drawing and the queries take the @ref sprite_id it converts to: a sprite is passed as it
     * is, and the id is good while the sprite is. A sprite about to go converts to nothing:
     * `sprite_id id = sprite::create(…)` does not compile, as the sprite would be gone at the end
     * of the line.
     *
     * There is no empty sprite: one moved from holds none, and anything else is made by create()
     * or sprite_builder. Code that has its sprite later holds a `std::optional <sprite>`.
     */
    class NEUTRINO_EXPORT sprite {
        public:
            /**
             * @brief A sprite of @p frames, in their order.
             * @throws std::runtime_error when there are no frames, a duration is not finite and
             *         positive, an image is not a picture of an uploaded atlas, @p loop is not a
             *         sprite_loop, a frame's duration is lost in the sum of the ones before it
             *         or that sum is past what a duration holds, or the application is not
             *         ready.
             */
            [[nodiscard]] static sprite create(std::span <const sprite_frame> frames, sprite_loop loop);
            /**
             * @brief A sprite of @p count consecutive pictures of one atlas, from @p first on, each
             *        shown for @p each: `create(sheet.address(4), 6, 80ms, sprite_loop::loop)`
             *        plays pictures 4 to 9.
             * @throws std::runtime_error when @p count is 0, the pictures run past the atlas's
             *         last, @p each is not finite and positive, the atlas is not uploaded, @p loop
             *         is not a sprite_loop, the sum of the durations is past what a duration
             *         holds, or the application is not ready.
             */
            [[nodiscard]] static sprite create(atlas_address first, std::size_t count, sim_duration each,
                                               sprite_loop loop);
            /**
             * @brief A still: one frame, @p image, that lasts forever. An instance of it never
             *        changes frame, never loops and never finishes; its duration is infinite.
             * @throws std::runtime_error when @p image is not a picture of an uploaded atlas, or
             *         the application is not ready.
             */
            [[nodiscard]] static sprite create(atlas_address image);

            sprite(sprite&& other) noexcept;
            sprite& operator=(sprite&& other) noexcept;
            sprite(const sprite&) = delete;
            sprite& operator=(const sprite&) = delete;
            ~sprite();

            /// @brief The id drawing and the queries take; good while this sprite is.
            operator sprite_id() const & noexcept;
            /// A sprite about to go gives no id: it would name a sprite already unregistered.
            operator sprite_id() const && = delete;
        private:
            explicit sprite(sprite_id id) noexcept;

            sprite_id m_id;
    };

    /**
     * @brief Builds a sprite a frame or a run of frames at a time, as image_bank_builder builds a
     *        bank:
     *
     * @code{.cpp}
     * sprite_builder b;
     * b.frame(sheet.address(12), 120ms).frame(sheet.address(13), 200ms).loop(sprite_loop::once);
     * sprite jump = std::move(b).build();
     * @endcode
     *
     * The frames are checked when they are added, the whole by build(). A sprite loops unless
     * loop() says otherwise.
     */
    class NEUTRINO_EXPORT sprite_builder {
        public:
            /// @brief Add a frame: @p image, shown for @p duration.
            /// @throws std::runtime_error when @p duration is not finite and positive, @p image is
            ///         not a picture of an uploaded atlas, or the application is not ready.
            sprite_builder& frame(atlas_address image, sim_duration duration);
            /// @brief Add @p count consecutive pictures of one atlas, from @p first on, each shown
            ///        for @p each.
            /// @throws std::runtime_error when @p count is 0, the pictures run past the atlas's
            ///         last, @p each is not finite and positive, the atlas is not uploaded, or the
            ///         application is not ready.
            sprite_builder& frames(atlas_address first, std::size_t count, sim_duration each);
            /// @brief What the sprite does after its last frame; sprite_loop::loop unless set.
            sprite_builder& loop(sprite_loop how) noexcept;

            /// @brief The sprite of the frames added, in their order.
            /// @throws std::runtime_error when no frame was added, the loop mode is not a
            ///         sprite_loop, a frame's duration is lost in the sum of the ones before it or
            ///         that sum is past what a duration holds, an image's atlas went since it was
            ///         added, or the application is not ready.
            [[nodiscard]] sprite build() &&;
        private:
            std::vector <sprite_frame> m_frames;
            sprite_loop m_loop = sprite_loop::loop;
    };

    // ------------------------------------------------------------------------------------
    // Queries
    // ------------------------------------------------------------------------------------

    /// @brief A sprite as a whole, as get_sprite_properties() gives it.
    struct sprite_properties {
        std::size_t frame_count; ///< at least 1
        sprite_loop loop;        ///< what it does after its last frame
        sim_duration duration;   ///< its frames' durations added up, where a looping sprite starts again; infinite for a still
    };

    /// @brief A frame of a sprite, as get_sprite_frame_properties() gives it.
    struct sprite_frame_properties {
        atlas_address image;   ///< the frame's picture
        sim_duration duration; ///< how long it is shown; infinite for a still
        neutrino::rect rect;   ///< the picture's own rectangle: {0, 0, width, height}
        fpoint pivot;          ///< where the picture is held when drawn, in its own pixels
    };

    /// @brief The frame count, the loop mode and the duration of @p sprite.
    /// @throws std::runtime_error for an unknown sprite: one that went, or an id no sprite gave.
    [[nodiscard]] NEUTRINO_EXPORT sprite_properties get_sprite_properties(sprite_id sprite);

    /// @brief Frame @p frame of @p sprite: its image and duration, and the image's rectangle and
    ///        pivot (get_picture_properties()).
    /// @throws std::runtime_error for an unknown sprite, a frame out of range, or an image whose
    ///         atlas went.
    [[nodiscard]] NEUTRINO_EXPORT sprite_frame_properties get_sprite_frame_properties(sprite_id sprite,
                                                                                      std::size_t frame);

    /**
     * @brief The frame @p sprite shows @p elapsed after its start.
     *
     * A frame is shown from its start up to, not including, its end: at a frame's end the next
     * one is shown. Past the sprite's duration a looping sprite starts again (at its duration,
     * frame 0) and a sprite played once stays on its last frame. A still shows frame 0 at any
     * time.
     *
     * Pure, with no instance: what animated tiles use with a clock of their own.
     *
     * @throws std::runtime_error for an unknown sprite, or an @p elapsed that is negative or not
     *         finite.
     */
    [[nodiscard]] NEUTRINO_EXPORT std::size_t sprite_frame_at(sprite_id sprite, sim_duration elapsed);
}
