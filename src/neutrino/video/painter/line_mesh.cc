//
// Created by igor on 09/12/2026.
//

#include "video/painter/line_mesh.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

namespace neutrino::detail::drawing {
    namespace {
        struct vec {
            float x{};
            float y{};
        };

        constexpr vec operator+(vec a, vec b) noexcept { return {a.x + b.x, a.y + b.y}; }
        constexpr vec operator-(vec a, vec b) noexcept { return {a.x - b.x, a.y - b.y}; }
        constexpr vec operator*(vec a, float s) noexcept { return {a.x * s, a.y * s}; }
        constexpr float dot(vec a, vec b) noexcept { return a.x * b.x + a.y * b.y; }
        constexpr float cross(vec a, vec b) noexcept { return a.x * b.y - a.y * b.x; }

        float length(vec a) noexcept {
            return std::hypot(a.x, a.y);
        }

        vec unit(vec a) noexcept {
            return a * (1.0f / length(a));
        }

        // Where in its pattern of @p period a line starts: @p offset, finite (set_line_style()
        // checks it), wrapped into [0, period).
        float pattern_phase(float offset, float period) noexcept {
            const double p = static_cast <double>(period);
            double phase = std::fmod(static_cast <double>(offset), p);
            if (phase < 0.0) {
                phase += p;
            }
            return phase < p ? static_cast <float>(phase) : 0.0f;   // -tiny + period rounds to it
        }

        // Left of the direction @p d as seen on screen, where y grows down.
        constexpr vec left_of(vec d) noexcept { return {d.y, -d.x}; }

        vec rotated(vec v, float angle) noexcept {
            const float c = std::cos(angle);
            const float s = std::sin(angle);
            return {v.x * c - v.y * s, v.x * s + v.y * c};
        }

        constexpr float pi = std::numbers::pi_v <float>;

        using rgba = sdlpp::fcolor;

        rgba fraction(const color& c) noexcept {
            return {static_cast <float>(c.r) / 255.0f, static_cast <float>(c.g) / 255.0f,
                    static_cast <float>(c.b) / 255.0f, static_cast <float>(c.a) / 255.0f};
        }

        rgba times(const rgba& a, const rgba& b) noexcept {
            return {a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a};
        }

        rgba mix(const rgba& a, const rgba& b, float t) noexcept {
            return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
        }

        // Colours spread evenly over 0..1 and interpolated between; @p t is clamped to 0..1.
        rgba spread(std::span <const rgba> stops, float t) noexcept {
            if (stops.size() == 1) {
                return stops.front();
            }
            const float x = std::clamp(t, 0.0f, 1.0f) * static_cast <float>(stops.size() - 1);
            const std::size_t i = std::min(static_cast <std::size_t>(x), stops.size() - 2);
            return mix(stops[i], stops[i + 1], x - static_cast <float>(i));
        }

        // The steps of a fan sweeping @p angle radians at @p radius whose chords stay within the
        // tolerance, and no step more than a quarter turn: a half turn in one step would be a
        // line with no area.
        int arc_steps(float angle, float radius) noexcept {
            const float quarter = pi * 0.5f;
            const float step = radius <= line_tolerance
                                   ? quarter
                                   : std::min(quarter, 2.0f * std::acos(1.0f - line_tolerance / radius));
            return static_cast <int>(std::clamp(std::ceil(angle / step), 1.0f, 256.0f));
        }

        // A point of a piece of the line, with where along the line (the arc length from its
        // first point) the segment arriving at it ends and the one leaving it starts: the same,
        // but at a closed line's first point, where they are its length and 0.
        struct path_point {
            vec p;
            float u_in{};
            float u_out{};
        };

        // A rail runs along the line at a fixed offset; the strips between the rails carry the
        // width gradient.
        struct rail {
            float offset{}; // along the left normal: positive to the left
            rgba colour;    // the width gradient's there
        };

        // How a piece of the line turns at one of its points. The segments' outer sides end
        // square at the point and a wedge fills between them; their inner sides meet on the
        // bisector where the segments are long enough, and overlap where they are not.
        struct joint {
            line_corner style{line_corner::sharp};
            bool wedge{false};      // the line turns here: a wedge fills its outer side
            float extent{0.0f};     // how far back along each segment the inner sides' meeting is
            float outer_sign{1.0f}; // the sign of the offsets on its outer side
            vec in_normal;          // the left normals of the segment arriving and the one leaving
            vec out_normal;
            vec arriving;           // the arriving segment's direction
            vec bisector;           // between the normals; the corner's point is on it
            float scale{0.0f};      // an offset times this, along the bisector, is on that rail's edges
            bool reverse{false};    // a U-turn
        };

        class builder {
            public:
                builder(line_mesh& out, std::span <const render_pos> centres, closed shape, const line_params& p,
                        const color& base)
                    : m_out(out), m_loop(shape == closed::yes), m_width(p.width), m_half(p.width * 0.5f),
                      m_ends(p.ends), m_corners(p.corners), m_cut_angle(p.cut_angle) {
                    m_c.reserve(centres.size());
                    for (const render_pos& c : centres) {
                        m_c.push_back({c.x, c.y});
                    }
                    const std::size_t n = m_c.size();
                    m_u.assign(1, 0.0f);
                    for (std::size_t i = 0; i + 1 < n; ++i) {
                        m_u.push_back(m_u.back() + length(m_c[i + 1] - m_c[i]));
                    }
                    if (m_loop) {
                        m_u.push_back(m_u.back() + length(m_c.front() - m_c.back()));
                    }
                    m_length = m_u.back();
                    // The length gradient runs over the pixels the line covers: an open line's
                    // from the outer edge of its first to that of its last.
                    m_lo = m_loop ? 0.0f : -0.5f;
                    m_hi = m_loop ? m_length : m_length + 0.5f;
                    for (const color& c : p.length_gradient) {
                        m_length_stops.push_back(fraction(c));
                    }
                    make_rails(p, base);
                }

                void draw(const line_style& style) {
                    if (style.pattern == line_pattern::dotted) {
                        draw_dots(style.spacing, style.offset);
                    } else if (style.pattern == line_pattern::dashed) {
                        draw_dashes(style.dash, style.gap, style.offset);
                    } else if (m_loop) {
                        m_pts.clear();
                        for (std::size_t k = 0; k < m_c.size(); ++k) {
                            m_pts.push_back({m_c[k], k == 0 ? m_length : m_u[k], m_u[k]});
                        }
                        emit(true, false);
                    } else {
                        piece(-0.5f, m_length + 0.5f);
                    }
                }

            private:
                // Where the line is at the arc length @p u, and which way it runs: an open line
                // goes on past its ends along its first and last segment; a closed one wraps.
                struct station {
                    vec p;
                    vec dir;
                };

                [[nodiscard]] std::size_t segment_count() const noexcept {
                    return m_loop ? m_c.size() : m_c.size() - 1;
                }

                [[nodiscard]] vec segment_dir(std::size_t i) const noexcept {
                    return unit(m_c[(i + 1) % m_c.size()] - m_c[i]);
                }

                [[nodiscard]] station at(float u) const noexcept {
                    const std::size_t last = segment_count() - 1;
                    if (!m_loop) {
                        if (u <= 0.0f) {
                            const vec d = segment_dir(0);
                            return {m_c.front() + d * u, d};
                        }
                        if (u >= m_length) {
                            const vec d = segment_dir(last);
                            return {m_c.back() + d * (u - m_length), d};
                        }
                    } else {
                        u = wrapped(u);
                    }
                    const auto it = std::ranges::upper_bound(m_u, u);
                    const std::size_t i = std::min(static_cast <std::size_t>(it - m_u.begin()) - 1, last);
                    const vec d = segment_dir(i);
                    return {m_c[i] + d * (u - m_u[i]), d};
                }

                // A closed line's arc length @p u brought into 0..length.
                [[nodiscard]] float wrapped(float u) const noexcept {
                    const float w = u - m_length * std::floor(u / m_length);
                    return w >= m_length ? 0.0f : w;
                }

                // The rails at the gradient's colours, and one at the centre line, round which
                // corners and ends turn.
                void make_rails(const line_params& p, const color& base) {
                    const std::size_t k = p.width_gradient.size();
                    std::vector <float> ts;
                    if (k >= 2) {
                        for (std::size_t j = 0; j < k; ++j) {
                            ts.push_back(static_cast <float>(j) / static_cast <float>(k - 1));
                        }
                    } else {
                        ts = {0.0f, 1.0f};
                    }
                    if (k < 2 || (k - 1) % 2 != 0) {
                        ts.insert(std::ranges::upper_bound(ts, 0.5f), 0.5f);
                    }
                    std::vector <rgba> stops;
                    for (const color& c : p.width_gradient) {
                        stops.push_back(fraction(c));
                    }
                    const rgba plain = m_length_stops.empty() ? fraction(base) : rgba{1.0f, 1.0f, 1.0f, 1.0f};
                    for (std::size_t j = 0; j < ts.size(); ++j) {
                        const float t = ts[j];
                        m_rails.push_back({m_width * (0.5f - t), stops.empty() ? plain : spread(stops, t)});
                        if (t == 0.5f) {
                            m_centre = j;
                        }
                    }
                }

                [[nodiscard]] rgba along(float u) const noexcept {
                    if (m_length_stops.empty()) {
                        return {1.0f, 1.0f, 1.0f, 1.0f};
                    }
                    return spread(m_length_stops, (u - m_lo) / (m_hi - m_lo));
                }

                int add(vec p, const rgba& c) {
                    m_out.vertices.push_back(sdlpp::vertex{.position = sdlpp::render_pos{p.x, p.y}, .color = c,
                                                           .tex_coord = sdlpp::uv_pos{}});
                    return static_cast <int>(m_out.vertices.size() - 1);
                }

                void triangle(int a, int b, int c) {
                    append_triangle(m_out, a, b, c);
                }

                void quad(int a, int b, int c, int d) {
                    triangle(a, b, c);
                    triangle(a, c, d);
                }

                // A cross-section: one vertex per rail at @p positions, in the colours at @p u.
                int section(const vec* positions, float u) {
                    const rgba l = along(u);
                    const int first = static_cast <int>(m_out.vertices.size());
                    for (std::size_t j = 0; j < m_rails.size(); ++j) {
                        add(positions[j], times(m_rails[j].colour, l));
                    }
                    return first;
                }

                // A straight cross-section through @p centre along the left normal @p normal.
                int section_at(vec centre, vec normal, float u) {
                    m_section.resize(m_rails.size());
                    for (std::size_t j = 0; j < m_rails.size(); ++j) {
                        m_section[j] = across(centre, normal, j);
                    }
                    return section(m_section.data(), u);
                }

                [[nodiscard]] vec across(vec centre, vec normal, std::size_t rail) const noexcept {
                    return rail == m_centre ? centre : centre + normal * m_rails[rail].offset;
                }

                // The strips between two cross-sections.
                void strip(int a, int b) {
                    for (int j = 0; j + 1 < static_cast <int>(m_rails.size()); ++j) {
                        quad(a + j, a + j + 1, b + j + 1, b + j);
                    }
                }

                // The rails on one side, from the centre out: @p side > 0 the left, else the right.
                void side_rails(float side, std::vector <std::size_t>& out) const {
                    out.clear();
                    if (side > 0.0f) {
                        for (std::size_t j = m_centre; j-- > 0;) {
                            out.push_back(j);
                        }
                    } else {
                        for (std::size_t j = m_centre + 1; j < m_rails.size(); ++j) {
                            out.push_back(j);
                        }
                    }
                }

                // A fan of rings round @p centre: ring q of the rails @p rails (from the centre
                // out) at the points @p at(rail, step), steps 0..@p steps.
                template<typename At>
                void fan(vec centre, const std::vector <std::size_t>& rails, int steps, const rgba& l, At at) {
                    const int middle = add(centre, times(m_rails[m_centre].colour, l));
                    int previous = -1;
                    for (const std::size_t j : rails) {
                        const rgba c = times(m_rails[j].colour, l);
                        const int ring = static_cast <int>(m_out.vertices.size());
                        for (int q = 0; q <= steps; ++q) {
                            add(at(j, q), c);
                        }
                        for (int q = 0; q < steps; ++q) {
                            if (previous < 0) {
                                triangle(middle, ring + q, ring + q + 1);
                            } else {
                                quad(previous + q, ring + q, ring + q + 1, previous + q + 1);
                            }
                        }
                        previous = ring;
                    }
                }

                // ---- pieces ----------------------------------------------------------------

                // An open piece of the line over [@p ua, @p ub]: the pixels it covers, from the
                // outer edge of the first to that of the last. Its end points are the centres
                // of those end pixels, and its ends are added there.
                void piece(float ua, float ub) {
                    if (ub - ua <= 1e-4f) {
                        return;
                    }
                    const float h = std::min(0.5f, (ub - ua) * 0.5f);
                    const float ea = ua + h;
                    const float eb = ub - h;
                    float from = ua;
                    float to = ub;
                    const bool round = m_ends == line_end::round;
                    if (m_ends == line_end::extended) {
                        const float x = std::max(0.5f, m_half);
                        from = ea - x;
                        to = eb + x;
                    } else if (round) {
                        from = ea;
                        to = eb;
                        if (to - from < 1e-3f) {
                            const station s = at(ea);
                            spot(s.p, s.dir, colour_u(ea, false), true);
                            return;
                        }
                    }
                    extract(from, to);
                    if (m_pts.size() < 2) {
                        return;
                    }
                    emit(false, round);
                }

                // The arc length the colours are read at: a closed line's wraps, its first point
                // being its length when a segment arrives there.
                [[nodiscard]] float colour_u(float u, bool arriving) const noexcept {
                    if (!m_loop) {
                        return u;
                    }
                    const float w = wrapped(u);
                    return arriving && w == 0.0f && u > 0.0f ? m_length : w;
                }

                // m_pts := the centre line from @p ua to @p ub with the points between them.
                void extract(float ua, float ub) {
                    m_pts.clear();
                    const station first = at(ua);
                    m_pts.push_back({first.p, colour_u(ua, false), colour_u(ua, false)});
                    const std::size_t n = m_c.size();
                    if (!m_loop) {
                        // Its first and last points are no corners: a piece reaching past them
                        // goes on along the end segments.
                        for (std::size_t k = 1; k + 1 < n; ++k) {
                            if (m_u[k] > ua && m_u[k] < ub) {
                                m_pts.push_back({m_c[k], m_u[k], m_u[k]});
                            }
                        }
                    } else {
                        const float turn = std::floor(ua / m_length);
                        for (int t = 0; (turn + static_cast <float>(t)) * m_length < ub && t < 4; ++t) {
                            const float origin = (turn + static_cast <float>(t)) * m_length;
                            for (std::size_t k = 0; k < n; ++k) {
                                const float u = origin + m_u[k];
                                if (u > ua && u < ub) {
                                    m_pts.push_back({m_c[k], k == 0 ? m_length : m_u[k], m_u[k]});
                                }
                            }
                        }
                    }
                    const station last = at(ub);
                    m_pts.push_back({last.p, colour_u(ub, true), colour_u(ub, true)});
                    // Points this close make no direction: drop them, keeping the ends.
                    std::size_t kept = 1;
                    for (std::size_t i = 1; i < m_pts.size(); ++i) {
                        if (length(m_pts[i].p - m_pts[kept - 1].p) < line_same_point) {
                            if (i + 1 == m_pts.size() && kept > 1) {
                                m_pts[kept - 1] = m_pts[i];
                            }
                            continue;
                        }
                        m_pts[kept++] = m_pts[i];
                    }
                    m_pts.resize(kept);
                }

                // The strips, corners and ends of the piece in m_pts: the whole of a closed line
                // (@p loop, no ends), or an open piece, with round ends when @p round_ends.
                void emit(bool loop, bool round_ends) {
                    make_joints(loop);
                    emit_segments();
                    emit_wedges();
                    if (round_ends) {
                        const std::size_t segs = m_dir.size();
                        cap(m_pts.front().p, m_dir.front() * -1.0f, left_of(m_dir.front()), m_pts.front().u_out);
                        cap(m_pts.back().p, m_dir[segs - 1], left_of(m_dir[segs - 1]), m_pts.back().u_in);
                    }
                }

                void make_joints(bool loop) {
                    const std::size_t n = m_pts.size();
                    const std::size_t segs = loop ? n : n - 1;
                    const std::size_t rails = m_rails.size();
                    m_dir.resize(segs);
                    m_len.resize(segs);
                    for (std::size_t i = 0; i < segs; ++i) {
                        const vec d = m_pts[(i + 1) % n].p - m_pts[i].p;
                        m_len[i] = length(d);
                        m_dir[i] = d * (1.0f / m_len[i]);
                    }
                    m_joints.assign(n, joint{});
                    m_in.resize(n * rails);
                    m_out_at.resize(n * rails);
                    // A segment between two corners lends each half its length; one with an end
                    // lends its corner all of it.
                    const auto share = [&](std::size_t seg) {
                        const bool both = loop || (seg > 0 && seg + 2 < n);
                        return m_len[seg] * (both ? 0.5f : 1.0f);
                    };
                    for (std::size_t k = 0; k < n; ++k) {
                        const vec p = m_pts[k].p;
                        vec* in = &m_in[k * rails];
                        vec* out = &m_out_at[k * rails];
                        if (!loop && (k == 0 || k + 1 == n)) {
                            const vec normal = left_of(k == 0 ? m_dir.front() : m_dir.back());
                            for (std::size_t j = 0; j < rails; ++j) {
                                in[j] = out[j] = across(p, normal, j);
                            }
                            continue;
                        }
                        const std::size_t prev = (k + segs - 1) % segs;
                        const std::size_t next = k % segs;
                        const vec a = m_dir[prev];
                        const vec b = m_dir[next];
                        const vec na = left_of(a);
                        const vec nb = left_of(b);
                        const float c = dot(a, b);
                        const float s = cross(a, b);
                        const bool straight = c > 1.0f - 1e-6f;
                        const bool reverse = 1.0f + c < 1e-6f;
                        // The angle between the segments: 180 degrees where the line runs on.
                        const float angle = std::acos(std::clamp(-c, -1.0f, 1.0f)) * (180.0f / pi);
                        line_corner style = m_corners;
                        if (style == line_corner::sharp && (reverse || angle < m_cut_angle)) {
                            style = line_corner::cut;
                        }
                        joint& jt = m_joints[k];
                        jt.style = style;
                        jt.wedge = !straight;
                        jt.reverse = reverse;
                        jt.outer_sign = dot(b, na) > 0.0f ? -1.0f : 1.0f;
                        jt.in_normal = na;
                        jt.out_normal = nb;
                        jt.arriving = a;
                        // Where the inner edges meet: on the bisector, this far back along each
                        // segment. Beyond what the segments lend, the inner side overlaps.
                        const float reach = reverse ? std::numeric_limits <float>::infinity()
                                                    : m_half * std::abs(s) / (1.0f + c);
                        const bool mitred = !reverse && reach <= share(prev) && reach <= share(next);
                        jt.extent = mitred ? reach : 0.0f;
                        if (!reverse) {
                            jt.bisector = unit(na + nb);
                            jt.scale = 1.0f / dot(jt.bisector, na);
                        }
                        for (std::size_t j = 0; j < rails; ++j) {
                            const float o = m_rails[j].offset;
                            if (j == m_centre) {
                                in[j] = out[j] = p;
                                continue;
                            }
                            const bool outer = o * jt.outer_sign > 0.0f;
                            if (straight || (!outer && mitred)) {
                                in[j] = out[j] = p + jt.bisector * (o * jt.scale);
                            } else {
                                in[j] = p + na * o;
                                out[j] = p + nb * o;
                            }
                        }
                    }
                }

                void emit_segments() {
                    const std::size_t n = m_pts.size();
                    const std::size_t rails = m_rails.size();
                    const std::size_t stops = m_length_stops.size();
                    for (std::size_t i = 0; i < m_dir.size(); ++i) {
                        const std::size_t k0 = i;
                        const std::size_t k1 = (i + 1) % n;
                        const float ua = m_pts[k0].u_out;
                        const float ub = m_pts[k1].u_in;
                        int previous = section(&m_out_at[k0 * rails], ua);
                        // The length gradient's stops inside the segment, clear of its corners.
                        if (stops >= 2) {
                            const float from = ua + m_joints[k0].extent;
                            const float to = ub - m_joints[k1].extent;
                            const vec normal = left_of(m_dir[i]);
                            for (std::size_t q = 0; q < stops; ++q) {
                                const float u = m_lo + (m_hi - m_lo) * static_cast <float>(q)
                                                       / static_cast <float>(stops - 1);
                                if (u <= from || u >= to) {
                                    continue;
                                }
                                const int cs = section_at(m_pts[k0].p + m_dir[i] * (u - ua), normal, u);
                                strip(previous, cs);
                                previous = cs;
                            }
                        }
                        strip(previous, section(&m_in[k1 * rails], ub));
                    }
                }

                // The wedges on the outer side of the corners: to the sharp corner's point, cut
                // straight, or round.
                void emit_wedges() {
                    const std::size_t rails = m_rails.size();
                    for (std::size_t k = 0; k < m_joints.size(); ++k) {
                        const joint& jt = m_joints[k];
                        if (!jt.wedge) {
                            continue;
                        }
                        const vec p = m_pts[k].p;
                        const rgba l = along(m_pts[k].u_in);
                        const vec* in = &m_in[k * rails];
                        const vec* out = &m_out_at[k * rails];
                        side_rails(jt.outer_sign, m_side);
                        if (jt.style == line_corner::sharp) {
                            fan(p, m_side, 2, l, [&](std::size_t j, int q) {
                                return q == 0 ? in[j] : q == 2 ? out[j] : p + jt.bisector * (m_rails[j].offset * jt.scale);
                            });
                            continue;
                        }
                        if (jt.style == line_corner::cut && jt.reverse) {
                            // Cut at the turn pixel's outer edge, as a flat end is.
                            const float u = m_pts[k].u_in;
                            const int back = section_at(p, jt.in_normal, u);
                            strip(back, section_at(p + jt.arriving * 0.5f, jt.in_normal, u));
                            continue;
                        }
                        if (jt.style == line_corner::cut) {
                            fan(p, m_side, 1, l, [&](std::size_t j, int q) { return q == 0 ? in[j] : out[j]; });
                            continue;
                        }
                        const vec from = jt.in_normal * jt.outer_sign;
                        const vec to = jt.out_normal * jt.outer_sign;
                        const float sweep = std::acos(std::clamp(dot(from, to), -1.0f, 1.0f));
                        float turn = cross(from, to);
                        if (std::abs(turn) < 1e-6f) {
                            turn = cross(from, jt.arriving);
                        }
                        const float sign = turn >= 0.0f ? 1.0f : -1.0f;
                        const int steps = arc_steps(sweep, m_half);
                        fan(p, m_side, steps, l, [&](std::size_t j, int q) {
                            if (q == 0) {
                                return in[j];
                            }
                            if (q == steps) {
                                return out[j];
                            }
                            const float angle = sign * sweep * static_cast <float>(q) / static_cast <float>(steps);
                            return p + rotated(from, angle) * std::abs(m_rails[j].offset);
                        });
                    }
                }

                // A half disc round the end point @p e beyond the line, which runs towards
                // -@p forward there with the left normal @p normal: its left half in the left
                // rails' colours, its right half in the right rails'.
                void cap(vec e, vec forward, vec normal, float u) {
                    const rgba l = along(u);
                    const int steps = arc_steps(pi * 0.5f, m_half);
                    for (const float side : {1.0f, -1.0f}) {
                        side_rails(side, m_side);
                        fan(e, m_side, steps, l, [&](std::size_t j, int q) {
                            const float o = m_rails[j].offset;
                            if (q == 0) {
                                return across(e, normal, j);
                            }
                            if (q == steps) {
                                return e + forward * std::abs(o);
                            }
                            const float angle = pi * 0.5f * static_cast <float>(q) / static_cast <float>(steps);
                            return e + normal * (o * std::cos(angle)) + forward * (std::abs(o) * std::sin(angle));
                        });
                    }
                }

                // A dot as wide as the line at @p centre, the line running along @p dir: a
                // square, or a disc whose halves have their sides' colours.
                void spot(vec centre, vec dir, float u, bool round) {
                    const vec normal = left_of(dir);
                    if (!round) {
                        const int back = section_at(centre - dir * m_half, normal, u);
                        strip(back, section_at(centre + dir * m_half, normal, u));
                        return;
                    }
                    const rgba l = along(u);
                    const int steps = arc_steps(pi, m_half);
                    for (const float side : {1.0f, -1.0f}) {
                        side_rails(side, m_side);
                        fan(centre, m_side, steps, l, [&](std::size_t j, int q) {
                            const float o = m_rails[j].offset;
                            const float r = std::abs(o);
                            if (q == 0) {
                                return centre - dir * r;
                            }
                            if (q == steps) {
                                return centre + dir * r;
                            }
                            const float angle = pi * static_cast <float>(q) / static_cast <float>(steps);
                            return centre + dir * (-std::cos(angle) * r) + normal * (std::sin(angle) * o);
                        });
                    }
                }

                // ---- patterns --------------------------------------------------------------

                // Dashes of @p dash pixels and gaps of @p gap, laid from the outer edge of the
                // first pixel: along an open line to the outer edge of its last, round a closed
                // one once.
                void draw_dashes(float dash, float gap, float offset) {
                    const float period = dash + gap;
                    // The pattern starts @p offset into its period at the line's first pixel edge.
                    // An open line's runs to the outer edge of its last pixel, the dash it starts
                    // in cut there too; a closed line's goes once round, a dash it starts in
                    // wrapping back over the line's end.
                    const float first = -0.5f - pattern_phase(offset, period);
                    const float limit = m_loop ? first + m_length : m_length + 0.5f;
                    for (std::size_t q = 0;; ++q) {
                        const float a = first + period * static_cast <float>(q);
                        if (a >= limit) {
                            break;
                        }
                        piece(m_loop ? a : std::max(a, -0.5f), std::min(a + dash, limit));
                    }
                }

                // Dots every @p spacing pixels from the first point, centred on pixels, the line
                // starting @p offset into the pattern: the first dot is @p spacing minus that in.
                void draw_dots(float spacing, float offset) {
                    const bool round = m_ends == line_end::round;
                    const float phase = pattern_phase(offset, spacing);
                    const float first = phase > 0.0f ? spacing - phase : 0.0f;
                    for (std::size_t q = 0;; ++q) {
                        const float u = first + spacing * static_cast <float>(q);
                        if (m_loop ? u >= m_length - 1e-4f : u > m_length + 1e-4f) {
                            break;
                        }
                        const station s = at(u);
                        spot(s.p, s.dir, colour_u(u, false), round);
                    }
                }

                line_mesh& m_out;
                bool m_loop;
                float m_width;
                float m_half;
                line_end m_ends;
                line_corner m_corners;
                float m_cut_angle;
                std::vector <vec> m_c;
                std::vector <float> m_u;
                float m_length{0.0f};
                float m_lo{0.0f};
                float m_hi{0.0f};
                std::vector <rgba> m_length_stops;
                std::vector <rail> m_rails;
                std::size_t m_centre{0};
                // Scratch for one piece.
                std::vector <path_point> m_pts;
                std::vector <vec> m_dir;
                std::vector <float> m_len;
                std::vector <joint> m_joints;
                std::vector <vec> m_in;
                std::vector <vec> m_out_at;
                std::vector <vec> m_section;
                std::vector <std::size_t> m_side;
        };
    }

    void append_triangle(line_mesh& out, int a, int b, int c) {
        const std::size_t n = out.indices.size();
        if (n >= 3) {
            const std::array <int, 3> last{out.indices[n - 3], out.indices[n - 2], out.indices[n - 1]};
            bool kept = false;
            for (int* v : {&a, &b, &c}) {
                if (std::ranges::find(last, *v) != last.end()) {
                    if (kept) {
                        out.vertices.push_back(out.vertices[static_cast <std::size_t>(*v)]);
                        *v = static_cast <int>(out.vertices.size() - 1);
                    }
                    kept = true;
                }
            }
        }
        out.indices.insert(out.indices.end(), {a, b, c});
    }

    void build_line(line_mesh& out, std::span <const render_pos> centres, closed shape, const line_params& p,
                    const line_style& style, const color& base) {
        builder(out, centres, shape, p, base).draw(style);
    }
}
