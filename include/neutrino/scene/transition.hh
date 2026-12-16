//
// Created by igor on 16/12/2026.
//

#pragma once

/**
 * @file transition.hh
 * @brief One scene changing into another: the window's last frame drawn over the new scene
 *        until the transition ends (painter.md §2.19, render_model.md R61).
 *
 * A transition is given to a stack call (scene_transitions.hh):
 * @code
 * replace_scene(std::make_unique<play_scene>(), my_iris{});
 * @endcode
 * It is a value: any movable type with these three members, held in a @ref transition.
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
 * runs ends it first; a change that leaves no scene drops its transition. A transition that
 * throws ends the application (R57).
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
        class running_transition;
    }

    /**
     * @brief What a transition's draw() is given: the old picture, and where it lands.
     *
     * The old picture is the window's last frame before the change, the pinned scene
     * excepted: its render area, at the window's pixel size, opaque. It covers area(), the
     * render area in render units.
     */
    class NEUTRINO_EXPORT transition_frame {
        public:
            /// @brief The window's last frame before the change: its render area, opaque.
            [[nodiscard]] const texture& old_picture() const noexcept;
            /// @brief The render area, in render units: where the old picture lands whole.
            [[nodiscard]] render_rect area() const noexcept;
            /// @brief @p part of area(), in old_picture()'s pixels; each edge is rounded to the
            ///        nearest pixel, so parts that meet give pixel rectangles that meet.
            [[nodiscard]] rect pixels(const render_rect& part) const;
            /**
             * @brief Draws @p part of the old picture, in render units of area(), onto @p dst,
             *        multiplied by @p tint: moved, stretched or faded.
             *
             * The part drawn is pixels(@p part): one with no area there draws nothing, as a
             * wipe's at its end. As draw_texture() draws: in render space, with the painter
             * state, the default one unless draw() changed it. ENFORCE: @p part is finite and
             * pixels(@p part) lies inside the old picture (an edge less than half a pixel
             * outside area() rounds onto it).
             */
            void draw_old(const render_rect& part, const render_rect& dst,
                          const color& tint = colors::white) const;
        private:
            friend class detail::running_transition;
            transition_frame(const texture& picture, render_rect area) noexcept;

            const texture* m_picture;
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
     * Made from any @ref transition_type, implicitly, so a stack call takes one as it is
     * written. A moved-from transition holds none; the stack calls refuse it.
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
