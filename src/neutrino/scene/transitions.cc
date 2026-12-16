//
// Created by igor on 16/12/2026.
//

#include <neutrino/scene/transitions.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <euler/random/random.hh>
#include <failsafe/enforce.hh>

#include "scene/builtin_transitions.hh"
#include "scene/running_transition.hh"

namespace neutrino::detail {
    std::vector <int> melt_delays(std::uint64_t seed, int columns) {
        std::vector <int> delays(static_cast <std::size_t>(std::max(columns, 0)));
        if (delays.empty()) {
            return delays;
        }
        euler::random_generator random(seed);
        delays[0] = random.uniform <int>(0, melt_longest_delay);
        for (std::size_t i = 1; i < delays.size(); ++i) {
            const int step = random.uniform <int>(0, 2) - 1;
            delays[i] = std::clamp(delays[i - 1] + step, 0, melt_longest_delay);
        }
        return delays;
    }

    double melt_fallen(double ticks) noexcept {
        if (!(ticks > 0.0)) {
            return 0.0;
        }
        // Doom's: a column at y falls y + 1 rows a tick below 16 rows, 8 rows a tick after.
        // From 0 that is 2^k − 1 after k ticks, up to 31 after 5.
        constexpr double fast_ticks = 5.0;
        if (ticks >= fast_ticks) {
            return 31.0 + 8.0 * (ticks - fast_ticks);
        }
        const double whole = std::floor(ticks);
        const double at = std::exp2(whole) - 1.0;
        const double next = std::exp2(whole + 1.0) - 1.0;
        return at + (next - at) * (ticks - whole);
    }

    double transition_progress(double elapsed, double duration) noexcept {
        if (!(duration > 0.0)) {
            return 1.0;
        }
        return std::min(elapsed / duration, 1.0);
    }

    std::uint8_t alpha_of(double amount) noexcept {
        return static_cast <std::uint8_t>(std::lround(255.0 * std::clamp(amount, 0.0, 1.0)));
    }
}

namespace neutrino {
    namespace {
        // ENFORCE: @p d is a duration a timed built-in takes.
        void check_duration(const char* name, sim_duration d) {
            ENFORCE(std::isfinite(d.count()) && d.count() >= 0.0f, std::string(name) + ": the duration",
                    d.count(), "s is not finite, or is below 0");
        }

        // ENFORCE: @p d is one of the four directions.
        void check_direction(const char* name, transition_direction d) {
            ENFORCE(d == transition_direction::left || d == transition_direction::right
                    || d == transition_direction::up || d == transition_direction::down,
                    std::string(name) + ": the direction", static_cast <int>(d), "is not left, right, up or down");
        }

        // The time since the change, summed from the fixed steps in double, so a duration
        // ends at the step that reaches it.
        class timeline {
            public:
                explicit timeline(sim_duration duration) noexcept
                    : m_duration(duration.count()) {
                }

                void update(sim_duration dt) noexcept {
                    m_elapsed += dt.count();
                }

                [[nodiscard]] double progress() const noexcept {
                    return detail::transition_progress(m_elapsed, m_duration);
                }

                [[nodiscard]] bool finished() const noexcept {
                    return m_elapsed >= m_duration;
                }
            private:
                double m_duration;
                double m_elapsed{0.0};
        };

        [[nodiscard]] color with_alpha(color c, std::uint8_t a) noexcept {
            c.a = a;
            return c;
        }

        // A part of the old picture and where it goes, the same size: draw_old moves it by
        // whole pixels and keeps them only when its size is the same float in both.
        void draw_moved(const transition_frame& f, float x, float y, float to_x, float to_y, float w, float h) {
            f.draw_old(render_rect{x, y, w, h}, render_rect{to_x, to_y, w, h});
        }

        class running_melt {
            public:
                explicit running_melt(const melt& m)
                    : m_delays(detail::melt_delays(m.seed, m.columns)),
                      m_ticks_per_second(detail::melt_ticks_per_second * m.speed),
                      m_longest(*std::max_element(m_delays.begin(), m_delays.end())) {
                }

                void update(sim_duration dt) noexcept {
                    m_elapsed += dt.count();
                }

                void draw(const transition_frame& f) const {
                    const render_rect area = f.area();
                    const double width = area.w;
                    const double height = area.h;
                    const double ticks = m_elapsed * m_ticks_per_second;
                    const auto n = static_cast <double>(m_delays.size());
                    float left = area.x;
                    for (std::size_t i = 0; i < m_delays.size(); ++i) {
                        // Neighbours share their edge, the same float. The width is the
                        // difference of the edges, exact: the area starts at 0, so an edge is
                        // at most twice the one before (Sterbenz). The right edge then comes
                        // back where the next column starts, and no pixel falls between them.
                        const float right = i + 1 == m_delays.size()
                                                ? static_cast <float>(static_cast <double>(area.x) + width)
                                                : static_cast <float>(area.x + width * static_cast <double>(i + 1) / n);
                        const double fallen = height * detail::melt_fallen(ticks - m_delays[i]) / detail::melt_rows;
                        if (fallen < height) {
                            // The column's top, what is still in the area, moved down.
                            const auto kept = static_cast <float>(height - fallen);
                            draw_moved(f, left, area.y, left, static_cast <float>(area.y + fallen), right - left, kept);
                        }
                        left = right;
                    }
                }

                [[nodiscard]] bool finished() const noexcept {
                    return detail::melt_fallen(m_elapsed * m_ticks_per_second - m_longest) >= detail::melt_rows;
                }
            private:
                std::vector <int> m_delays;
                double m_ticks_per_second;
                int m_longest;
                double m_elapsed{0.0};
        };

        class running_crossfade {
            public:
                explicit running_crossfade(const crossfade& c) noexcept
                    : m_time(c.duration) {
                }

                void update(sim_duration dt) noexcept { m_time.update(dt); }

                void draw(const transition_frame& f) const {
                    const std::uint8_t a = detail::alpha_of(1.0 - m_time.progress());
                    if (a == 0) {
                        return;
                    }
                    f.draw_old(f.area(), f.area(), color{255, 255, 255, a});
                }

                [[nodiscard]] bool finished() const noexcept { return m_time.finished(); }
            private:
                timeline m_time;
        };

        class running_fade_through {
            public:
                explicit running_fade_through(const fade_through& t) noexcept
                    : m_time(t.duration), m_color(t.color) {
                }

                void update(sim_duration dt) noexcept { m_time.update(dt); }

                void draw(const transition_frame& f) const {
                    const double p = m_time.progress();
                    const render_rect area = f.area();
                    if (p < 0.5) {
                        // The old picture under the colour, which rises over it.
                        f.draw_old(area, area);
                        const std::uint8_t a = detail::alpha_of(2.0 * p);
                        if (a > 0) {
                            detail::fill_whole_pixels(area, with_alpha(m_color, a));
                        }
                        return;
                    }
                    // The colour over the new scene, falling.
                    const std::uint8_t a = detail::alpha_of(2.0 - 2.0 * p);
                    if (a > 0) {
                        detail::fill_whole_pixels(area, with_alpha(m_color, a));
                    }
                }

                [[nodiscard]] bool finished() const noexcept { return m_time.finished(); }
            private:
                timeline m_time;
                color m_color;
        };

        class running_wipe {
            public:
                explicit running_wipe(const wipe& w) noexcept
                    : m_time(w.duration), m_direction(w.direction) {
                }

                void update(sim_duration dt) noexcept { m_time.update(dt); }

                void draw(const transition_frame& f) const {
                    const render_rect area = f.area();
                    const double p = m_time.progress();
                    const double x1 = static_cast <double>(area.x) + area.w;
                    const double y1 = static_cast <double>(area.y) + area.h;
                    // The old picture is what the edge has not passed yet.
                    render_rect part = area;
                    switch (m_direction) {
                        case transition_direction::left:
                            part.w = static_cast <float>(area.w * (1.0 - p));
                            break;
                        case transition_direction::right:
                            part.x = static_cast <float>(area.x + area.w * p);
                            part.w = static_cast <float>(x1 - part.x);
                            break;
                        case transition_direction::up:
                            part.h = static_cast <float>(area.h * (1.0 - p));
                            break;
                        case transition_direction::down:
                            part.y = static_cast <float>(area.y + area.h * p);
                            part.h = static_cast <float>(y1 - part.y);
                            break;
                    }
                    f.draw_old(part, part);
                }

                [[nodiscard]] bool finished() const noexcept { return m_time.finished(); }
            private:
                timeline m_time;
                transition_direction m_direction;
        };

        class running_slide {
            public:
                explicit running_slide(const slide& s) noexcept
                    : m_time(s.duration), m_direction(s.direction) {
                }

                void update(sim_duration dt) noexcept { m_time.update(dt); }

                void draw(const transition_frame& f) const {
                    const render_rect a = f.area();
                    const double p = m_time.progress();
                    // The part of the old picture still in the area, moved by the distance.
                    const auto dx = static_cast <float>(a.w * p);
                    const auto dy = static_cast <float>(a.h * p);
                    const auto w = static_cast <float>(a.w - static_cast <double>(dx));
                    const auto h = static_cast <float>(a.h - static_cast <double>(dy));
                    switch (m_direction) {
                        case transition_direction::left:
                            draw_moved(f, a.x + dx, a.y, a.x, a.y, w, a.h);
                            break;
                        case transition_direction::right:
                            draw_moved(f, a.x, a.y, a.x + dx, a.y, w, a.h);
                            break;
                        case transition_direction::up:
                            draw_moved(f, a.x, a.y + dy, a.x, a.y, a.w, h);
                            break;
                        case transition_direction::down:
                            draw_moved(f, a.x, a.y, a.x, a.y + dy, a.w, h);
                            break;
                    }
                }

                [[nodiscard]] bool finished() const noexcept { return m_time.finished(); }
            private:
                timeline m_time;
                transition_direction m_direction;
        };
    }

    melt::operator transition() const {
        ENFORCE(columns >= 1 && columns <= 4096, "melt: columns", columns, "is outside 1 to 4096");
        ENFORCE(std::isfinite(speed) && speed > 0.0f, "melt: the speed", speed, "is not finite and above 0");
        return running_melt{*this};
    }

    crossfade::operator transition() const {
        check_duration("crossfade", duration);
        return running_crossfade{*this};
    }

    fade_through::operator transition() const {
        check_duration("fade_through", duration);
        ENFORCE(color.a == 255, "fade_through: the colour is not opaque: its alpha is", int{color.a});
        return running_fade_through{*this};
    }

    wipe::operator transition() const {
        check_duration("wipe", duration);
        check_direction("wipe", direction);
        return running_wipe{*this};
    }

    slide::operator transition() const {
        check_duration("slide", duration);
        check_direction("slide", direction);
        return running_slide{*this};
    }
}
