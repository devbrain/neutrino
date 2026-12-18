//
// Created by igor on 18/12/2026.
//

#include <neutrino/video/sprite/sprite_instance.hh>

#include <algorithm>
#include <cmath>
#include <limits>

#include <failsafe/enforce.hh>

#include "services/service_access.hh"
#include "video/sprite/sprite_registry.hh"

namespace neutrino {
    namespace {
        void check_time(sim_duration t, const char* what) {
            ENFORCE(std::isfinite(t.count()) && t.count() >= 0.0f,
                    "A sprite instance's", what, "is finite and not negative; got", t.count(), "s");
        }

        // (in_cycle + dt) mod duration, for in_cycle in [0, duration) and a finite dt >= 0. The
        // float sum is what a frame's end is compared with, so it is used whenever it holds; when
        // it overflows, the wrap is taken from dt's own remainder instead, so no infinity appears.
        float wrap(float in_cycle, float dt, float duration) {
            const float sum = in_cycle + dt;
            if (std::isfinite(sum)) {
                return std::fmod(sum, duration); // exact: in [0, duration)
            }
            const float rest = std::fmod(dt, duration); // exact: in [0, duration)
            const float to_end = duration - in_cycle;
            if (rest >= to_end) {
                return rest - to_end; // below rest, so below the duration
            }
            // Below the duration, but the sum may round up to it: the float under it instead.
            return std::min(rest + in_cycle, std::nextafter(duration, 0.0f));
        }
    }

    sprite_instance::sprite_instance(sprite_id sprite, sim_duration start)
        : m_sprite(sprite),
          m_elapsed(start),
          m_frame(0) {
        const registered_sprite& s = require_sprite_registry().get(sprite);
        check_time(start, "start");
        const sim_duration duration = s.duration();
        if (start >= duration) {
            if (s.loop == sprite_loop::once) {
                m_elapsed = duration;
                m_finish_pending = true;
            } else {
                m_elapsed = sim_duration{std::fmod(start.count(), duration.count())};
            }
        }
        m_frame = s.frame_at(m_elapsed);
    }

    sprite_event sprite_instance::advance(sim_duration dt) {
        const registered_sprite& s = require_sprite_registry().get(m_sprite);
        check_time(dt, "advance");
        const sim_duration duration = s.duration();
        sprite_event events = sprite_event::none;
        if (!std::isfinite(duration.count())) {
            // A still: its one frame, for ever. Its time only grows, and stops short of infinity.
            const sim_duration t = m_elapsed + dt;
            m_elapsed = std::isfinite(t.count()) ? t : sim_duration{std::numeric_limits <float>::max()};
        } else if (s.loop == sprite_loop::once) {
            if (m_finish_pending) {
                m_finish_pending = false;
                events |= sprite_event::finished;
            } else if (m_elapsed < duration) {
                sim_duration t = m_elapsed + dt;
                if (t >= duration) {
                    t = duration;
                    events |= sprite_event::finished;
                }
                m_elapsed = t;
            }
        } else {
            if (m_elapsed + dt >= duration) {
                events |= sprite_event::looped;
                m_elapsed = sim_duration{wrap(m_elapsed.count(), dt.count(), duration.count())};
            } else {
                m_elapsed += dt;
            }
        }
        const std::size_t shown = s.frame_at(m_elapsed);
        if (shown != m_frame) {
            events |= sprite_event::frame_changed;
            m_frame = shown;
        }
        m_last = events;
        return events;
    }

    bool sprite_instance::frame_changed() const noexcept {
        return has(m_last, sprite_event::frame_changed);
    }

    bool sprite_instance::looped() const noexcept {
        return has(m_last, sprite_event::looped);
    }

    bool sprite_instance::finished() const noexcept {
        return has(m_last, sprite_event::finished);
    }

    std::size_t sprite_instance::frame() const noexcept {
        return m_frame;
    }

    sim_duration sprite_instance::elapsed() const noexcept {
        return m_elapsed;
    }

    sprite_id sprite_instance::sprite() const noexcept {
        return m_sprite;
    }
}
