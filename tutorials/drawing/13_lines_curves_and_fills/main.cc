//
// Neutrino Drawing Tutorial 13: Lines, Curves and Fills
//
// A brix-style board drawn with the painter's geometry (<neutrino/video/painter/draw_lines.hh>
// and draw_curves.hh), each picture one call where brix needed several:
// 1. Lasers  -- one draw_line five pixels wide each, horizontal, vertical and diagonal, its
//               width_gradient the alphas of brix's five one-pixel lines, pulsing.
// 2. Cursor  -- one draw_rect three pixels wide, where brix drew three rectangles; its
//               width_gradient runs from the outside in.
// 3. Gems    -- fill_polygon: the convex ones cut as fans, the star and the cross by ear
//               clipping, the pearls and the lasers' emitters filled from ellipse().
// 4. A curve -- a cubic Bezier beam with round ends and colours along its length, drawn
//               through cubic_bezier()'s points; drag its four points with the mouse.
//
// Controls: arrows move the cursor, Space selects its tile, B draws the lasers and the cursor
// brix's way (five lines, three rectangles), T makes every curve coarse (a tolerance of 6
// pixels), P shows the Bezier's points, Escape quits.
//

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/line_style.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>

#include <neutrino/entry_point.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {
    using neutrino::color;
    using neutrino::point;
    using neutrino::rect;
    using neutrino::render_pos;

    constexpr int logical_width = 640;
    constexpr int logical_height = 360;
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // The board: 8 x 8 tiles of 36 pixels.
    constexpr int tile = 36;
    constexpr int cells = 8;
    constexpr int board_x = 16;
    constexpr int board_y = 24;
    constexpr int board_size = tile * cells;
    constexpr rect board{board_x, board_y, board_size, board_size};

    // The curve's panel, right of the board.
    constexpr rect panel{322, board_y, 302, board_size};

    constexpr color background{14, 16, 24, 255};
    constexpr color tile_dark{28, 32, 46, 255};
    constexpr color tile_light{36, 41, 58, 255};
    constexpr color panel_fill{20, 23, 34, 255};
    constexpr color frame_light{120, 126, 160, 255};
    constexpr color frame_mid{70, 75, 102, 255};
    constexpr color frame_dark{34, 37, 52, 255};
    constexpr color text_bright{220, 220, 235, 255};
    constexpr color text_dim{130, 134, 160, 255};
    constexpr color cursor_yellow{255, 255, 0, 255};   // brix's CURSOR_COLOR
    constexpr color selected_white{255, 255, 255, 255}; // brix's SELECTED_COLOR

    // The tolerance T switches to: coarse enough to see each curve's straight pieces.
    constexpr float coarse_tolerance = 6.0f;

    // ---- text ----------------------------------------------------------------------------

    /// The 8x8 BIOS font, registered while this lives; it converts to the font_id that
    /// draw_text() takes.
    class bios_text {
        public:
            bios_text()
                : m_font(neutrino::register_font(neutrino::bios_font::cga_8x8,
                                                 neutrino::atlas_texture_format::automatic,
                                                 neutrino::texture_filter::nearest)) {
            }

            ~bios_text() {
                neutrino::unregister_font(m_font);
            }

            bios_text(const bios_text&) = delete;
            bios_text& operator =(const bios_text&) = delete;

            operator neutrino::font_id() const noexcept {
                return m_font;
            }

        private:
            neutrino::font_id m_font;
    };

    // ---- pulses --------------------------------------------------------------------------

    /// brix's beam_func: over one pulse, as @p t goes from 0 to 1, rises from 0 to @p peak and
    /// falls back.
    [[nodiscard]] std::uint8_t pulse(int peak, float t) {
        const float rise = t < 0.5f ? 2.0f * t : 2.0f * (1.0f - t);
        return static_cast <std::uint8_t>(static_cast <float>(peak) * rise);
    }

    /// Where a pulse of @p period seconds is at @p time, from 0 to 1, started @p phase in.
    [[nodiscard]] float beat(float time, float period, float phase) {
        const float t = time / period + phase;
        return t - std::floor(t);
    }

    /// @p colours each given twice. A gradient's colours are spread evenly across the line, so
    /// over a line as many pixels wide as there are colours, a colour given twice holds over its
    /// own pixel and does not blend into the next.
    [[nodiscard]] std::vector <color> each_twice(std::span <const color> colours) {
        std::vector <color> out;
        out.reserve(2 * colours.size());
        for (const color& c : colours) {
            out.push_back(c);
            out.push_back(c);
        }
        return out;
    }

    /// The centre of pixel @p p, where a line through @p p runs. Fills take positions, lines
    /// take pixels: a disc filled round this centre sits on the line.
    [[nodiscard]] render_pos centre_of(point p) {
        return {static_cast <float>(p.x) + 0.5f, static_cast <float>(p.y) + 0.5f};
    }

    /// The pixel at the centre of tile (@p col, @p row).
    [[nodiscard]] constexpr point tile_centre(int col, int row) {
        return {board_x + col * tile + tile / 2, board_y + row * tile + tile / 2};
    }

    // ---- lasers --------------------------------------------------------------------------

    struct laser {
        point from;
        point to;
        float period; ///< seconds per pulse
        float phase;  ///< where in its pulse it starts, 0 to 1
    };

    constexpr std::array lasers{
        laser{tile_centre(0, 2), tile_centre(7, 2), 1.1f, 0.0f}, // along a row
        laser{tile_centre(5, 0), tile_centre(5, 7), 1.4f, 0.3f}, // down a column
        laser{tile_centre(0, 7), tile_centre(7, 0), 0.9f, 0.6f}, // across the diagonal
    };

    /// brix's five lines, left to right across the beam: the core opaque, the rest pulsing.
    [[nodiscard]] std::array <color, 5> beam_colours(float t) {
        const color outer{255, 0, 0, pulse(128, t)};
        const color inner{255, 0, 0, pulse(200, t)};
        const color core{255, 0, 0, 255};
        return {outer, inner, core, inner, outer};
    }

    /// One laser, one call: a line five pixels wide whose width_gradient is the five colours.
    void draw_beam(const laser& l, float t) {
        const auto colours = beam_colours(t);
        neutrino::line_params p;
        p.width = 5.0f;
        p.width_gradient = each_twice(colours);
        neutrino::draw_line(l.from, l.to, p);
    }

    /// brix's draw_laser(): five one-pixel lines side by side, shifted across x for a vertical
    /// beam and across y for any other, so a diagonal one is a stack of five lines.
    void draw_beam_brix_way(const laser& l, float t) {
        const auto colours = beam_colours(t);
        const bool vertical = l.from.x == l.to.x;
        for (int k = 0; k < 5; ++k) {
            const int dx = vertical ? k - 2 : 0;
            const int dy = vertical ? 0 : k - 2;
            neutrino::draw_line(point{l.from.x + dx, l.from.y + dy}, point{l.to.x + dx, l.to.y + dy},
                                colours[static_cast <std::size_t>(k)]);
        }
    }

    /// The emitter at either end of a laser: a dark disc with a red core.
    void draw_emitter(point at, float tolerance) {
        neutrino::fill_polygon(neutrino::ellipse(centre_of(at), 6.0f, 6.0f, tolerance), color{70, 24, 28, 255});
        neutrino::fill_polygon(neutrino::ellipse(centre_of(at), 3.0f, 3.0f, tolerance), color{255, 90, 80, 255});
    }

    // ---- the cursor ----------------------------------------------------------------------

    /// brix's cursor, from the outside in: the outer and inner rectangles pulse, half a beat
    /// apart, round an opaque middle one.
    [[nodiscard]] std::array <color, 3> cursor_colours(color base, float t) {
        color outer = base;
        color inner = base;
        outer.a = pulse(255, t);
        inner.a = pulse(255, t < 0.5f ? t + 0.5f : t - 0.5f);
        return {outer, base, inner};
    }

    /// One rectangle three pixels wide round @p r: a wider line grows to both sides, so it
    /// covers the border pixels of r grown by one, r, and r shrunk by one.
    void draw_cursor(const rect& r, color base, float t) {
        const auto colours = cursor_colours(base, t);
        neutrino::line_params p;
        p.width = 3.0f;
        p.width_gradient = each_twice(colours);
        neutrino::draw_rect(r, p);
    }

    /// brix's draw_cursor(): three one-pixel rectangles.
    void draw_cursor_brix_way(const rect& r, color base, float t) {
        const auto colours = cursor_colours(base, t);
        neutrino::draw_rect(rect{r.x - 1, r.y - 1, r.w + 2, r.h + 2}, colours[0]);
        neutrino::draw_rect(r, colours[1]);
        neutrino::draw_rect(rect{r.x + 1, r.y + 1, r.w - 2, r.h - 2}, colours[2]);
    }

    // ---- gems ----------------------------------------------------------------------------

    enum class gem : std::uint8_t { ruby, emerald, sapphire, topaz, amethyst, pearl };

    struct gem_look {
        color body;
        color shine;
    };

    constexpr std::array <gem_look, 6> looks{
        gem_look{{214, 38, 64, 255}, {255, 170, 180, 200}},  // ruby
        gem_look{{40, 180, 96, 255}, {180, 255, 200, 200}},  // emerald
        gem_look{{52, 104, 230, 255}, {170, 200, 255, 200}}, // sapphire
        gem_look{{240, 190, 40, 255}, {255, 245, 190, 220}}, // topaz
        gem_look{{150, 70, 200, 255}, {225, 190, 255, 200}}, // amethyst
        gem_look{{226, 222, 210, 255}, {255, 255, 255, 230}}, // pearl
    };

    /// A fixed scatter over the board, neighbours mostly different.
    [[nodiscard]] gem gem_at(int col, int row) {
        return static_cast <gem>((col * 7 + row * 3 + (col * row) % 5) % 6);
    }

    using shape = std::vector <render_pos>;

    /// @p n corners round @p c, every other one at @p r_odd, starting straight up: a regular
    /// polygon when the radii are equal, a star when they differ.
    [[nodiscard]] shape ring(render_pos c, int n, float r_even, float r_odd) {
        shape out;
        out.reserve(static_cast <std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const float angle = 6.28318531f * static_cast <float>(i) / static_cast <float>(n) - 1.57079633f;
            const float r = i % 2 == 0 ? r_even : r_odd;
            out.push_back({c.x + r * std::cos(angle), c.y + r * std::sin(angle)});
        }
        return out;
    }

    /// The outline of gem @p g centred on @p c. Each is a simple polygon; the ruby, emerald,
    /// sapphire and pearl are convex, the topaz (a star) and the amethyst (a cross) are not.
    [[nodiscard]] shape gem_shape(gem g, render_pos c, float tolerance) {
        const float x = c.x;
        const float y = c.y;
        switch (g) {
            case gem::ruby:
                return {{x, y - 13}, {x + 10, y}, {x, y + 13}, {x - 10, y}};
            case gem::emerald:
                return {{x - 5, y - 13}, {x + 5, y - 13}, {x + 10, y - 8}, {x + 10, y + 8},
                        {x + 5, y + 13}, {x - 5, y + 13}, {x - 10, y + 8}, {x - 10, y - 8}};
            case gem::sapphire:
                return ring(c, 6, 13.0f, 13.0f);
            case gem::topaz:
                return ring(c, 10, 14.0f, 6.0f);
            case gem::amethyst: {
                constexpr float arm = 4.5f;
                constexpr float reach = 12.0f;
                return {{x - arm, y - reach}, {x + arm, y - reach}, {x + arm, y - arm},
                        {x + reach, y - arm}, {x + reach, y + arm}, {x + arm, y + arm},
                        {x + arm, y + reach}, {x - arm, y + reach}, {x - arm, y + arm},
                        {x - reach, y + arm}, {x - reach, y - arm}, {x - arm, y - arm}};
            }
            case gem::pearl:
                return neutrino::ellipse(c, 11.0f, 11.0f, tolerance);
        }
        return {};
    }

    /// @p s scaled by @p k about @p c, then moved by @p offset. Scaling keeps a polygon simple.
    [[nodiscard]] shape scaled(const shape& s, render_pos c, float k, render_pos offset) {
        shape out;
        out.reserve(s.size());
        for (const render_pos p : s) {
            out.push_back({c.x + (p.x - c.x) * k + offset.x, c.y + (p.y - c.y) * k + offset.y});
        }
        return out;
    }

    /// A gem: a translucent shadow, the body, and a smaller lighter copy as its shine.
    void draw_gem(gem g, render_pos c, float tolerance) {
        const shape body = gem_shape(g, c, tolerance);
        const gem_look& look = looks[static_cast <std::size_t>(g)];
        neutrino::fill_polygon(scaled(body, c, 1.0f, {2.0f, 2.0f}), color{0, 0, 0, 110});
        neutrino::fill_polygon(body, look.body);
        neutrino::fill_polygon(scaled(body, c, 0.4f, {-3.0f, -3.0f}), look.shine);
    }

    /// A bevelled frame just outside @p r: one draw_rect three pixels wide, light outside and
    /// dark inside.
    void draw_frame(const rect& r) {
        neutrino::line_params p;
        p.width = 3.0f;
        p.width_gradient = {frame_light, frame_mid, frame_dark};
        neutrino::draw_rect(rect{r.x - 2, r.y - 2, r.w + 4, r.h + 4}, p);
    }

    // ---- the scene -----------------------------------------------------------------------

    class lines_scene final : public neutrino::base_scene {
        public:
            void on_enter() override {
                std::cout << "[Drawing 13] Lines, curves and fills:\n"
                             "  the board's three lasers are one draw_line each, the cursor one draw_rect,\n"
                             "  the gems fill_polygon; the panel's beam is a cubic Bezier (drag its points)\n"
                             "Arrows: cursor, Space: select, B: brix's way, T: coarse curves, P: points, "
                             "Escape: quit\n";
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::left))  m_cursor.x = std::max(0, m_cursor.x - 1);
                if (in.pressed(neutrino::key::right)) m_cursor.x = std::min(cells - 1, m_cursor.x + 1);
                if (in.pressed(neutrino::key::up))    m_cursor.y = std::max(0, m_cursor.y - 1);
                if (in.pressed(neutrino::key::down))  m_cursor.y = std::min(cells - 1, m_cursor.y + 1);
                if (in.pressed(neutrino::key::space)) m_selected = !m_selected;
                if (in.pressed(neutrino::key::b))     m_brix_way = !m_brix_way;
                if (in.pressed(neutrino::key::t))     m_coarse = !m_coarse;
                if (in.pressed(neutrino::key::p))     m_show_points = !m_show_points;

                drag(in);
                m_time += dt.count();
            }

            void render() override {
                neutrino::draw_rect_fill(rect{0, 0, logical_width, logical_height}, background);
                draw_board();
                draw_panel();
                draw_keys();
            }

        private:
            [[nodiscard]] float tolerance() const {
                return m_coarse ? coarse_tolerance : neutrino::curve_tolerance;
            }

            // ---- the board -----------------------------------------------------------------

            void draw_board() const {
                neutrino::draw_text(point{board_x, 8}, m_brix_way ? "brix's way: 5 lines, 3 rects"
                                                                  : "one draw_line, one draw_rect",
                                    m_font, {.color = text_bright});
                draw_frame(board);
                for (int row = 0; row < cells; ++row) {
                    for (int col = 0; col < cells; ++col) {
                        const rect r{board_x + col * tile, board_y + row * tile, tile, tile};
                        neutrino::draw_rect_fill(r, (col + row) % 2 == 0 ? tile_dark : tile_light);
                        draw_gem(gem_at(col, row), centre_of(tile_centre(col, row)), tolerance());
                    }
                }

                for (const laser& l : lasers) {
                    const float t = beat(m_time, l.period, l.phase);
                    if (m_brix_way) {
                        draw_beam_brix_way(l, t);
                    } else {
                        draw_beam(l, t);
                    }
                    draw_emitter(l.from, tolerance());
                    draw_emitter(l.to, tolerance());
                }

                const rect cursor{board_x + m_cursor.x * tile, board_y + m_cursor.y * tile, tile, tile};
                const color base = m_selected ? selected_white : cursor_yellow;
                const float t = beat(m_time, 1.0f, 0.0f);
                if (m_brix_way) {
                    draw_cursor_brix_way(cursor, base, t);
                } else {
                    draw_cursor(cursor, base, t);
                }
            }

            // ---- the curve's panel ---------------------------------------------------------

            void draw_panel() const {
                neutrino::draw_rect_fill(panel, panel_fill);
                draw_frame(panel);

                const auto& [p0, c0, c1, p1] = m_bezier;
                const std::vector <render_pos> curve = neutrino::cubic_bezier(p0, c0, c1, p1, tolerance());

                // The control polygon, dashed: the scene's line_style applies to draw_polyline.
                {
                    const auto state = neutrino::scoped_state();
                    neutrino::set_line_style(neutrino::line_style::dashed(4.0f, 4.0f));
                    neutrino::line_params guide;
                    guide.width_gradient = {text_dim};
                    neutrino::draw_polyline(std::span <const render_pos>(m_bezier), guide);
                }

                // The beam: white across, fading at its edges; coloured along its length. The two
                // gradients multiply.
                neutrino::line_params beam;
                beam.width = 9.0f;
                beam.ends = neutrino::line_end::round;
                beam.corners = neutrino::line_corner::round;
                beam.width_gradient = {color{255, 255, 255, 40}, color{255, 255, 255, 255}, color{255, 255, 255, 40}};
                beam.length_gradient = {neutrino::colors::deep_sky_blue, neutrino::colors::orchid,
                                        neutrino::colors::gold};
                neutrino::draw_polyline(curve, beam);

                if (m_show_points) {
                    for (const render_pos q : curve) {
                        const int x = static_cast <int>(std::floor(q.x + 0.5f));
                        const int y = static_cast <int>(std::floor(q.y + 0.5f));
                        neutrino::draw_rect_fill(rect{x - 1, y - 1, 3, 3}, neutrino::colors::white);
                    }
                }

                for (std::size_t i = 0; i < m_bezier.size(); ++i) {
                    const bool end = i == 0 || i == 3;
                    const bool held = m_dragged == i;
                    const render_pos at{m_bezier[i].x + 0.5f, m_bezier[i].y + 0.5f};
                    const color c = held ? neutrino::colors::white : end ? text_bright : neutrino::colors::orange;
                    neutrino::fill_polygon(neutrino::ellipse(at, 4.5f, 4.5f, tolerance()), c);
                }

                const std::string count = "cubic_bezier: 4 points in, " + std::to_string(curve.size()) + " out";
                neutrino::draw_text(point{panel.x + 6, panel.y + 6}, count, m_font, {.color = text_bright});
                neutrino::draw_text(point{panel.x + 6, panel.y + 16},
                                    m_coarse ? "tolerance 6 px" : "tolerance 0.25 px",
                                    m_font, {.color = text_dim});
                neutrino::draw_text(point{panel.x, 8}, "drag the four points", m_font, {.color = text_bright});
            }

            /// Picks the nearest of the Bezier's points within reach when the left button goes
            /// down, and moves it with the pointer, kept inside the panel, while it is held.
            void drag(const neutrino::input_snapshot& in) {
                const render_pos at = in.pointer().render;
                if (in.pressed(neutrino::mouse_button::left)) {
                    m_dragged.reset();
                    float best = 10.0f * 10.0f;
                    for (std::size_t i = 0; i < m_bezier.size(); ++i) {
                        const float dx = m_bezier[i].x + 0.5f - at.x;
                        const float dy = m_bezier[i].y + 0.5f - at.y;
                        if (dx * dx + dy * dy < best) {
                            best = dx * dx + dy * dy;
                            m_dragged = i;
                        }
                    }
                }
                if (!in.held(neutrino::mouse_button::left)) {
                    m_dragged.reset();
                }
                if (m_dragged) {
                    const float x = std::clamp(std::floor(at.x), static_cast <float>(panel.x + 6),
                                               static_cast <float>(panel.x + panel.w - 7));
                    const float y = std::clamp(std::floor(at.y), static_cast <float>(panel.y + 30),
                                               static_cast <float>(panel.y + panel.h - 7));
                    m_bezier[*m_dragged] = {x, y};
                }
            }

            void draw_keys() const {
                neutrino::draw_rect_fill(rect{0, logical_height - 16, logical_width, 16}, color{0, 0, 0, 150});
                neutrino::draw_text(point{logical_width / 2, logical_height - 12},
                                    "ARROWS CURSOR  SPACE SELECT  B BRIX  T COARSE  P POINTS  ESC QUIT",
                                    m_font, {.color = text_bright, .align = neutrino::text_align::center});
                neutrino::draw_text(point{board_x, board_y + board_size + 8},
                                    m_coarse ? "T: every curve at 6 px tolerance" : "fills: fans and ear clipping",
                                    m_font, {.color = text_dim});
            }

            bios_text m_font;
            point m_cursor{3, 4};
            bool m_selected{false};
            bool m_brix_way{false};
            bool m_coarse{false};
            bool m_show_points{false};
            /// The Bezier's start, its two control points and its end, as pixels.
            std::array <render_pos, 4> m_bezier{
                render_pos{350.0f, 290.0f}, render_pos{372.0f, 70.0f},
                render_pos{560.0f, 300.0f}, render_pos{600.0f, 84.0f}};
            std::optional <std::size_t> m_dragged;
            float m_time{0.0f};
    };

    class tutorial_app final : public neutrino::application {
        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <lines_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 13: Lines, Curves and Fills";
                cfg.width = window_width;
                cfg.height = window_height;
                cfg.flags = neutrino::window_flags::resizable;
                cfg.logical_size = neutrino::dim{logical_width, logical_height};
                cfg.scale = neutrino::scale_mode::letterbox;
                return cfg;
            }
    };
} // namespace

NEUTRINO_MAIN(tutorial_app)
