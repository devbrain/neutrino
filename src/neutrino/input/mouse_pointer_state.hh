//
// Created by igor on 20/12/2026.
//

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <neutrino/geometry_types.hh>
#include <neutrino/video/image/image.hh>
#include <sdlpp/input/mouse.hh>

namespace neutrino::detail {
    /// @brief A frame as SDL plays it: which of the pointer's frames, and for how long
    ///        (0: for good).
    struct pointer_step {
        std::size_t frame;
        std::uint32_t duration_ms;
        friend bool operator==(const pointer_step&, const pointer_step&) = default;
    };

    /// @brief What SDL is to play from now on, @p elapsed_ms after frame 0 of a pointer began.
    struct pointer_resume {
        std::vector <pointer_step> steps; ///< in the order SDL plays them
        std::uint64_t begins_at_ms;       ///< where the first step begins on the frames' timeline
    };

    /**
     * @brief Where a pointer of frames lasting @p durations is @p elapsed_ms after its frame 0
     *        began, as the frames SDL is to play from now on. SDL plays a new cursor from its
     *        first frame, so a pointer made again at a new scale starts from where it is:
     *
     *   - one frame: that frame;
     *   - played once (the last duration is 0): the frame it is on, for what is left of it, and
     *     the frames after it; once on its last frame, that frame alone;
     *   - looping: the frames from the one it is on, round to the one before it, each for its
     *     whole duration (the frame it is on starts again).
     *
     * @p durations holds at least one; only the last may be 0, which is how a pointer played
     * once is told from a looping one.
     */
    [[nodiscard]] pointer_resume resume_pointer(std::span <const std::uint32_t> durations, std::uint64_t elapsed_ms);

    /**
     * @brief The pointer the game set (input/mouse_pointer.hh): its frames at one render pixel
     *        to one image pixel, and the SDL cursor made from them at the window's scale.
     *
     * application_scoped (R38): made by the first set_mouse_pointer(), destroyed when the
     * application quits, which destroys the cursor and so puts the system's arrow back.
     * Main thread only.
     */
    class mouse_pointer_state {
        public:
            /// @brief A frame as kept: RGBA8888, straight alpha, and its time in milliseconds
            ///        (0: shown for good).
            struct frame {
                image picture;
                std::uint32_t duration_ms;
            };

            /// @brief Point with @p frames (at least one, all of one size, only the last
            ///        lasting 0), held at @p hotspot in their pixels, made at the window's scale
            ///        now; they begin at @p now_ms (SDL's clock). If SDL refuses, the refusal is
            ///        logged and the pointer before stays.
            void set(std::vector <frame> frames, fpoint hotspot, std::uint64_t now_ms);
            /// @brief As set() above, beginning now.
            void set(std::vector <frame> frames, fpoint hotspot);

            /// @brief Point with the system's arrow; the frames go.
            void reset();

            /// @brief The window's scale may have changed: if it did, make the pointer again at
            ///        the new one at @p now_ms, from where its frames are (resume_pointer()).
            ///        Nothing without frames.
            void refresh(std::uint64_t now_ms);
            /// @brief As refresh() above, now.
            void refresh();

            /// @brief The frames as given, at one to one; empty with the system's arrow.
            [[nodiscard]] const std::vector <frame>& frames() const noexcept { return m_frames; }
            /// @brief Where the frames are held, in their own pixels.
            [[nodiscard]] fpoint hotspot() const noexcept { return m_hotspot; }
            /// @brief The scale the cursor was made at; 0 with the system's arrow.
            [[nodiscard]] int scale() const noexcept { return m_scale; }
            /// @brief The SDL cursor made from the frames; empty with the system's arrow.
            [[nodiscard]] const sdlpp::cursor& cursor() const noexcept { return m_cursor; }
            /// @brief The pictures the cursor was made from, scaled, in the order SDL plays them.
            [[nodiscard]] const std::vector <image>& made_pictures() const noexcept { return m_made; }
            /// @brief Their durations, as SDL was given them.
            [[nodiscard]] const std::vector <std::uint32_t>& made_durations() const noexcept {
                return m_made_durations;
            }
            /// @brief The hotspot SDL was given, in the scaled pictures' pixels.
            [[nodiscard]] point made_hotspot() const noexcept { return m_made_hotspot; }

        private:
            /// Makes and shows the cursor for @p steps at @p factor; false, logged under
            /// @p call, when SDL refuses (nothing changes then).
            bool show(std::span <const pointer_step> steps, int factor, const char* call);

            std::vector <frame> m_frames;
            fpoint m_hotspot{0.0f, 0.0f};
            int m_scale = 0;
            std::uint64_t m_begin_ms = 0;  // when frame 0 began, on SDL's clock
            sdlpp::cursor m_cursor;
            std::vector <image> m_made;
            std::vector <std::uint32_t> m_made_durations;
            point m_made_hotspot{0, 0};
    };

    /// @brief The running application's pointer state, made now if it does not exist yet.
    ///        ENFORCE: the application scope is open.
    [[nodiscard]] mouse_pointer_state& require_mouse_pointer();
    /// @brief The pointer state, or null when no pointer was set or the application quit.
    [[nodiscard]] mouse_pointer_state* maybe_mouse_pointer() noexcept;

    /// @brief The factor a pointer is scaled by now: the window coordinates one render pixel
    ///        spans, rounded to a whole number, at least 1.
    [[nodiscard]] int mouse_pointer_scale();

    /// @brief A new RGBA8888 image of @p picture, each pixel made a @p factor x @p factor block
    ///        (nearest-neighbour): its pixels only, without its colour and alpha modulation and
    ///        without its surface properties (an SDL hotspot among them would override the one
    ///        SDL is given); an error when SDL cannot make or fill it.
    [[nodiscard]] sdlpp::expected <image, std::string> scale_nearest(const image& picture, int factor);
}
