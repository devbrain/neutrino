//
// Created by igor on 16/12/2026.
//

#pragma once

/**
 * @file transition.hh
 * @brief One scene changing into another: the window's last frame drawn over the new scene
 *        until the transition ends.
 *
 * A transition is given to a stack call (scene_stack.hh):
 * @code
 * replace_scene(std::make_unique<play_scene>(), my_iris{});
 * @endcode
 * It is a value: any movable type with these three members, held in a
 * @ref neutrino::transition "transition".
 * @code
 * struct my_iris {
 *     void update(sim_duration dt);               // once per fixed step
 *     void draw(const transition_frame& f) const; // over the new scene, every frame
 *     bool finished() const;                      // read after each update
 * };
 * @endcode
 *
 * The change is made at once. The new scene (pushed, replacing, or uncovered by a pop) is
 * entered and drawn every frame, but held while the transition runs: no fixed_update() and no
 * input. It gets on_pause() when the change is made and on_resume() when the transition ends.
 * update() runs once per fixed step, before the scenes', unless a pinned scene with
 * @c pauses_below stops the stack. draw() runs every frame, after the new scene's render() and
 * compositor, onto its picture, with the default painter state. A change while a transition
 * runs ends it first; a change that leaves no scene drops its transition. The old picture is
 * the stack as it is at the change: of several changes in one event pump, a later one shows
 * the stack the earlier ones left. A reset of the renderer that loses the old picture ends
 * the transition at the next fixed step, and draw() is not called meanwhile. A transition
 * that throws ends the application.
 */

#include <concepts>
#include <memory>
#include <type_traits>
#include <utility>

#include <neutrino/coordinates.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/neutrino_export.h>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/video/color.hh>

namespace neutrino {
    class texture;

    namespace detail {
        struct old_picture;
        class running_transition;
    }

    /**
     * @brief What a transition's draw() is given: the old picture, and where it lands.
     *
     * The old picture is the window's last frame before the change, the pinned scene
     * excepted: the window pixels whose centres are in its render area, opaque. It covers
     * area(), the render area in render units, and lies on the window's pixel grid. Where
     * the render area reaches past the window (an overscan, an integer scale on a smaller
     * window), it holds nothing: draw_old() draws none of that part, and what is below shows.
     */
    class NEUTRINO_EXPORT transition_frame {
        public:
            /// @brief The window's last frame before the change: its render area, opaque.
            [[nodiscard]] const texture& old_picture() const noexcept;
            /// @brief The render area, in render units: where the old picture lands whole.
            [[nodiscard]] render_rect area() const noexcept;
            /// @brief @p part of area(), in old_picture()'s pixels: the pixels whose centres are
            ///        in it, so parts that meet give pixel rectangles that meet. An edge less
            ///        than half a pixel outside area() is taken on its edge: it takes no pixel
            ///        outside.
            [[nodiscard]] rect pixels(const render_rect& part) const;
            /**
             * @brief Draws @p part of the old picture, in render units of area(), onto @p dst,
             *        multiplied by @p tint: moved, stretched or faded.
             *
             * A part with no area draws nothing, as a wipe's at its end. It is drawn in whole
             * pixels of the target, which lies on the window's pixel grid as the old picture
             * does. Drawn where it was, it lands on the pixels it came from, pixels(@p part).
             * Drawn at its own size, those pixels move by whole pixels as they are, so parts
             * moved together still meet; a part with no pixel there draws nothing. Drawn at
             * another size, it covers the pixels whose centres are in @p dst with the old
             * pixels from the one under the first one's centre to the one under the last
             * one's, stretched: parts that meet cover pixels that meet, and a part narrower
             * than a pixel draws too. Only the pixels that take an old pixel the window
             * showed are drawn: what the window did not show, where the render area reached
             * past it, is not. Nothing is drawn outside the render area, as with every draw.
             * With the painter state's blend and clip, the default state unless
             * draw() changed it. ENFORCE: @p part is finite and pixels(@p part) lies inside
             * the old picture.
             */
            void draw_old(const render_rect& part, const render_rect& dst,
                          const color& tint = colors::white) const;
        private:
            friend class detail::running_transition;
            transition_frame(const detail::old_picture& picture, render_rect area) noexcept;

            const detail::old_picture* m_picture;
            render_rect m_area;
    };

    /**
     * @brief What a transition is: a movable type with update(sim_duration), a const
     *        draw(const transition_frame&) and a const finished() that answers a bool.
     */
    template<class T>
    concept transition_type = std::movable <T>
                              && requires(T& t, const T& c, sim_duration dt, const transition_frame& f) {
                                  t.update(dt);
                                  c.draw(f);
                                  { c.finished() } -> std::convertible_to <bool>;
                              };

    /**
     * @brief Any transition, held by value: move-only, as an effect is a value.
     *
     * Made from any @ref neutrino::transition_type "transition_type", implicitly, so a stack call
     * takes one as it is written. A moved-from transition holds none; the stack calls refuse it.
     */
    class transition {
        public:
            /// @brief Holds none.
            transition() noexcept = default;

            /// @brief Holds @p t.
            template<class T>
                requires (!std::same_as <std::remove_cvref_t <T>, transition>)
                         && transition_type <std::remove_cvref_t <T>>
            transition(T&& t) // NOLINT(google-explicit-constructor): a stack call takes one as written
                : m_held(std::make_unique <held <std::remove_cvref_t <T>>>(std::forward <T>(t))) {
            }

            transition(transition&&) noexcept = default;
            transition& operator=(transition&&) noexcept = default;
            transition(const transition&) = delete;
            transition& operator=(const transition&) = delete;
            ~transition() = default;

            /// @brief True when it holds one.
            [[nodiscard]] explicit operator bool() const noexcept { return m_held != nullptr; }

            /// @brief The held transition's update(). It must hold one.
            void update(sim_duration dt) { m_held->update(dt); }
            /// @brief The held transition's draw(). It must hold one.
            void draw(const transition_frame& f) const { m_held->draw(f); }
            /// @brief The held transition's finished(). It must hold one.
            [[nodiscard]] bool finished() const { return m_held->finished(); }
        private:
            struct any_held {
                virtual ~any_held() = default;
                virtual void update(sim_duration dt) = 0;
                virtual void draw(const transition_frame& f) const = 0;
                [[nodiscard]] virtual bool finished() const = 0;
            };

            template<class T>
            struct held final : any_held {
                template<class U>
                explicit held(U&& v) : value(std::forward <U>(v)) {
                }
                void update(sim_duration dt) override { value.update(dt); }
                void draw(const transition_frame& f) const override { value.draw(f); }
                [[nodiscard]] bool finished() const override { return static_cast <bool>(value.finished()); }
                T value;
            };

            std::unique_ptr <any_held> m_held;
    };
}
