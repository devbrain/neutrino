//
// Neutrino Drawing Tutorial 15: Meshes and Effects
//
// A flag waving on its pole, a card turning over, a lens over a map, heat haze over a desert
// road, and a board turned in 3-D: each is a picture or a texture drawn through a grid whose
// corners an effect moves.
//
// Controls: 1-5 the board's effect, G the grid lines, H the haze, Space pauses, Escape goes
// back to the cards. Over the map, the mouse moves the lens.
//
// ==========================================================================================
// THEORY: A PICTURE ON A GRID
// ==========================================================================================
//
// The GPU draws a picture onto a rectangle as two triangles. Each corner says where it lands
// on the screen and which point of the picture it shows: its uv, from 0 to 1 across and down
// the picture. Inside a triangle the GPU spreads the picture evenly between the three
// corners. Move a corner and the picture follows it, but only in straight lines: a triangle
// can stretch, slant and turn a picture, never bend it.
//
// To bend it, lay a grid over the rectangle, two triangles to a cell, and move the corners
// one by one. Each cell is still straight, but a wave over 20 cells looks curved, as a circle
// drawn with 20 sides looks round:
//
//      the grid as laid                  its corners moved
//    +----+----+----+----+             +----+
//    |    |    |    |    |             |     \----+         +
//    +----+----+----+----+             +----+      \----+---/|
//    |    |    |    |    |             |     \----+     |    |
//    +----+----+----+----+             +----+      \----+---/+
//                                                         (and so on)
//
// An effect is a function of the whole grid. It can move the corners (a wave), change their
// colour (a shade), or point them at other parts of the picture (a lens). Effects run one
// after another, each on the grid the one before left.
//
// ==========================================================================================
// THEORY: TURNING IN 3-D
// ==========================================================================================
//
// Turn a card about its vertical axis by an angle a, and a point x from its middle goes to
// x * cos(a) across and x * sin(a) away from you. Seen from a distance E, a point z further
// away looks E / (E + z) as large, so the far edge shrinks and the near one grows:
// perspective.
//
// The grid's corners land exactly where perspective puts them. Inside a cell, though, the
// GPU still spreads the picture evenly, where true perspective would squeeze the far part,
// so the picture bends a little along each cell's diagonal. The error falls with the square
// of the cell size: on the default grid of 9 x 9 cells, a picture 128 pixels across, turned
// any way, is less than half a pixel off, too little to see.
//
// Past 90 degrees you see the card's back, mirrored. A card flip shows its back picture
// there instead, turned 180 degrees less, so it reads the right way round. Shade darkens the
// corners that went away, as a surface turned from the light gets darker.
//
// ==========================================================================================
// THEORY: A LENS
// ==========================================================================================
//
// Moving the corners moves the picture; changing their uv changes what the picture shows
// under them. A magnifying glass leaves every corner where it is and points those near its
// centre at points nearer the centre:
//
//      uv = c + (uv - c) * s,   s = 1/m + (1 - 1/m) * (d/r)^2
//
// c is the centre, d a corner's distance from it, r the lens' radius, m its power. At the
// centre s is 1/m: the picture m times as large. At the rim s is 1, as outside, so the lens
// has no edge but the ring drawn round it.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
// Five panels. The pictures are painted in code, pixel by pixel, into one atlas: the flag,
// the card's two faces and the map.
//
//   +-----------+-----------+-----------+
//   | the flag  | the card  | the lens  |    pictures
//   +-----------+--+--------+-----------+
//   | the haze     | the board          |    a layer's texture; a texture made once
//   +--------------+--------------------+
//
// - The flag: per_corner, a rule for one corner. Each corner moves up and down along a sine
//   that runs away from the pole, more the further it is from the pole, and gets darker on
//   the slopes facing away. 20 cells across, one down: the wave runs across only.
// - The card: rotate_3d turns it, with shade. advance() turns it 60 degrees a second.
// - The lens: per_corner again, changing uv, not positions, on 48 x 32 cells.
// - The haze: the desert is an on-demand layer of its own, 292 x 128 pixels, drawn once.
//   The compositor draws it, then the band round its horizon again, from the layer's
//   texture, through wave_horizontal: one cell across, one a pixel high down. The clip keeps
//   the band's rows, moved sideways, inside the desert picture.
// - The board: a brix-style board drawn once into a texture with compose(), then drawn every
//   frame through 1 rotate_3d, 2 both skews, 3 perspective, 4 pinch_punch or
//   5 wave_vertical.
// - G adds one more effect to each mesh: one that changes nothing and keeps a copy of the
//   grid, so its lines can be drawn over the mesh.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
//   draw_mesh(dst, source, {effects...}, {.grid = {cols, rows}, .source = part})
//
//   dst        where the grid is laid, in render units
//   source     an atlas picture or a texture: a layer's, a canvas, one made with compose()
//   effects    called in order with the whole grid (a mesh_grid): the built-in ones of
//              mesh_effects.hh, per_corner(rule), or any function of a mesh_grid&
//   grid       the cells across and down; 9 x 9 by default
//   source     a part of the source, in its own pixels; unset, all of it
//
// The scene owns its effects: they are members, fixed_update() changes them or advance()s
// them, render() draws them. Paused, nothing advances them, and everything stands still.
// They are values: draw_mesh() takes a copy, so the card can draw its back with a copy of
// its turn, 180 degrees less.
//
// A picture never shows its neighbours on the atlas page, wherever an effect points a
// corner: a triangle that would is cut along the picture's edge.
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Draw the flag with .grid = {4, 1}: the waves turn into zigzags.
// - Set the card's perspective to 0: it turns flat, like a sprite squeezed sideways.
// - Draw the board with .grid = {1, 1}, press 1 and G: two triangles, and the picture bends
//   along their diagonal as the board turns.
// - Give the lens a power of 0.8: it shrinks what is under it. Below 2/3 the picture folds
//   over near the rim.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/texture_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/composition.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/draw_mesh.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/mesh_effects.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/texture/texture.hh>
#include <tutorials.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

namespace {
    using neutrino::color;
    using neutrino::point;
    using neutrino::rect;
    using neutrino::render_pos;
    using neutrino::render_rect;

    constexpr float tau = 2.0f * std::numbers::pi_v <float>;
    constexpr float degree = std::numbers::pi_v <float> / 180.0f;

    // ---- the panels, in render units -----------------------------------------------------

    constexpr rect flag_panel{8, 8, 200, 170};
    constexpr rect card_panel{216, 8, 200, 170};
    constexpr rect lens_panel{424, 8, 208, 170};
    constexpr rect haze_panel{8, 186, 308, 152};
    constexpr rect board_panel{324, 186, 308, 152};

    // The pictures' sizes, and where they are drawn: the flag three times as large, the
    // card and the map twice.
    constexpr int flag_w = 50;
    constexpr int flag_h = 32;
    constexpr render_rect flag_place{36.0f, 40.0f, 150.0f, 96.0f};
    constexpr int card_w = 40;
    constexpr int card_h = 56;
    constexpr render_rect card_place{276.0f, 42.0f, 80.0f, 112.0f};
    constexpr int map_w = 96;
    constexpr int map_h = 64;
    constexpr render_rect map_place{432.0f, 32.0f, 192.0f, 128.0f};

    constexpr float lens_radius = 34.0f;   // render units
    constexpr float lens_power = 2.2f;     // how much larger the lens' centre shows

    // The desert: a layer of its own pixels, drawn one to a render unit into its panel.
    constexpr neutrino::dim desert_size{292, 128};
    constexpr rect desert_place{16, 202, 292, 128};
    constexpr int horizon = 70;                   // in the desert's pixels
    constexpr rect haze_band{0, 56, 292, 36};     // the part that shimmers, in its pixels

    // The board: 8 x 8 tiles of 12 pixels in a texture, drawn as large; through any of its
    // effects, it stays inside its panel.
    constexpr int board_tiles = 8;
    constexpr int board_tile = 12;
    constexpr int board_pixels = board_tiles * board_tile;
    constexpr render_rect board_place{430.0f, 226.0f, 96.0f, 96.0f};

    constexpr color background{18, 20, 30, 255};
    constexpr color panel_fill{26, 29, 42, 255};
    constexpr color frame{70, 75, 102, 255};
    constexpr color text_bright{220, 220, 235, 255};
    constexpr color text_dim{130, 134, 160, 255};
    constexpr color grid_line{255, 255, 255, 110};
    constexpr color clear{0, 0, 0, 0};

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

    // ---- pictures ------------------------------------------------------------------------

    /// A number from 0 to 1 that looks random, the same for the same (x, y).
    [[nodiscard]] float hash01(int x, int y) {
        std::uint32_t h = static_cast <std::uint32_t>(x) * 374761393u + static_cast <std::uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13u)) * 1274126177u;
        h ^= h >> 16u;
        return static_cast <float>(h >> 8u) / 16777216.0f;
    }

    /// @p c with its colour, not its alpha, multiplied by @p k (0..1).
    [[nodiscard]] color darker(color c, float k) {
        const auto scale = [k](std::uint8_t v) {
            return static_cast <std::uint8_t>(std::lround(static_cast <float>(v) * k));
        };
        return color{scale(c.r), scale(c.g), scale(c.b), c.a};
    }

    /// A @p w x @p h picture whose pixel (x, y) is paint(x, y).
    template<typename Paint>
    [[nodiscard]] neutrino::image picture(int w, int h, Paint paint) {
        auto b = neutrino::rgba_image_builder(neutrino::dim{w, h});
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                b.set(x, y, paint(x, y));
            }
        }
        return std::move(b).build();
    }

    /// The flag: three stripes and a sun by the pole.
    [[nodiscard]] color flag_at(int x, int y) {
        const float dx = static_cast <float>(x) - 13.5f;
        const float dy = static_cast <float>(y) - 15.5f;
        if (dx * dx + dy * dy <= 36.0f) {
            return color{250, 204, 48, 255};
        }
        if (y < flag_h / 3) {
            return color{34, 62, 150, 255};
        }
        if (y < 2 * flag_h / 3) {
            return color{240, 238, 228, 255};
        }
        return color{196, 40, 44, 255};
    }

    /// A playing card's corners are cut: the first and last pixel of the first and last rows.
    [[nodiscard]] bool card_corner(int x, int y) {
        return (x == 0 || x == card_w - 1) && (y == 0 || y == card_h - 1);
    }

    /// The card's face: a red diamond, and a small one in two corners.
    [[nodiscard]] color card_front_at(int x, int y) {
        if (card_corner(x, y)) {
            return clear;
        }
        if (x == 0 || y == 0 || x == card_w - 1 || y == card_h - 1) {
            return color{60, 60, 72, 255};
        }
        const auto diamond = [x, y](float cx, float cy, float rx, float ry) {
            return std::abs(static_cast <float>(x) - cx) / rx + std::abs(static_cast <float>(y) - cy) / ry <= 1.0f;
        };
        if (diamond(19.5f, 27.5f, 10.0f, 15.0f) || diamond(6.5f, 8.5f, 3.0f, 4.5f) || diamond(32.5f, 46.5f, 3.0f, 4.5f)) {
            return color{204, 32, 44, 255};
        }
        return color{246, 242, 230, 255};
    }

    /// The card's back: a lattice in a white frame.
    [[nodiscard]] color card_back_at(int x, int y) {
        if (card_corner(x, y)) {
            return clear;
        }
        if (x == 0 || y == 0 || x == card_w - 1 || y == card_h - 1) {
            return color{60, 60, 72, 255};
        }
        if (x <= 2 || y <= 2 || x >= card_w - 3 || y >= card_h - 3) {
            return color{240, 240, 245, 255};
        }
        if ((x + y) % 6 == 0 || (x - y + 60) % 6 == 0) {
            return color{100, 140, 220, 255};
        }
        return color{38, 66, 150, 255};
    }

    /// The map: an island in the sea, with a forest, a mountain and a town, and a faint grid
    /// of latitudes and longitudes.
    [[nodiscard]] color map_at(int x, int y) {
        const float dx = (static_cast <float>(x) - 46.0f) / 38.0f;
        const float dy = (static_cast <float>(y) - 32.0f) / 24.0f;
        const float angle = std::atan2(dy, dx);
        const float d = std::sqrt(dx * dx + dy * dy) + 0.10f * std::sin(5.0f * angle) + 0.06f * std::sin(9.0f * angle + 1.0f);
        color c;
        if (d < 0.14f) {
            c = color{236, 236, 240, 255};                          // the mountain's snow
        } else if (d < 0.32f) {
            c = color{140, 116, 92, 255};                           // the mountain
        } else if (d < 0.84f) {
            c = hash01(x, y) < 0.22f ? color{36, 96, 48, 255} : color{84, 152, 70, 255};
        } else if (d < 0.96f) {
            c = color{222, 204, 146, 255};                          // the beach
        } else if (d < 1.12f) {
            c = color{70, 140, 196, 255};                           // the shallows
        } else {
            const bool wave = y % 5 == 2 && (x + 3 * (y / 5)) % 9 < 3;
            c = wave ? color{70, 120, 190, 255} : color{30, 70, 142, 255};
        }
        if (x >= 26 && x <= 31 && y >= 38 && y <= 41) {
            c = y <= 39 ? color{200, 56, 44, 255} : color{232, 222, 196, 255};   // the town
        }
        if (x % 16 == 0 || y % 16 == 0) {
            c = darker(c, 0.8f);
        }
        return c;
    }

    /// The pictures, in the order of art's addresses.
    [[nodiscard]] neutrino::image_atlas build_art() {
        neutrino::image_bank bank;
        bank.entries.push_back({picture(flag_w, flag_h, flag_at), 0});
        bank.entries.push_back({picture(card_w, card_h, card_front_at), 1});
        bank.entries.push_back({picture(card_w, card_h, card_back_at), 2});
        bank.entries.push_back({picture(map_w, map_h, map_at), 3});
        return neutrino::build_atlas(bank);
    }

    /// The atlas of build_art(), registered while this lives; it makes itself again after a
    /// device reset.
    class art {
        public:
            art()
                : art(build_art()) {
            }

            ~art() {
                neutrino::unregister_atlas(m_atlas);
            }

            art(const art&) = delete;
            art& operator =(const art&) = delete;

            [[nodiscard]] neutrino::atlas_address flag() const { return m_flag; }
            [[nodiscard]] neutrino::atlas_address card_front() const { return m_card_front; }
            [[nodiscard]] neutrino::atlas_address card_back() const { return m_card_back; }
            [[nodiscard]] neutrino::atlas_address map() const { return m_map; }

        private:
            explicit art(neutrino::image_atlas atlas)
                : m_flag(atlas.address(0)),
                  m_card_front(atlas.address(1)),
                  m_card_back(atlas.address(2)),
                  m_map(atlas.address(3)),
                  m_atlas(neutrino::register_atlas(std::move(atlas), neutrino::atlas_texture_format::rgba,
                                                   neutrino::texture_filter::nearest, [] { return build_art(); })) {
            }

            neutrino::atlas_address m_flag;
            neutrino::atlas_address m_card_front;
            neutrino::atlas_address m_card_back;
            neutrino::atlas_address m_map;
            neutrino::atlas_id m_atlas;
    };

    // ---- the board -----------------------------------------------------------------------

    /// The board, drawn into its texture: tiles, gems on some of them, and a frame. Drawn once,
    /// and again only if the GPU loses the texture.
    void draw_board() {
        constexpr std::array <color, 5> gems{
            color{231, 76, 60, 255}, color{241, 196, 15, 255}, color{46, 204, 113, 255},
            color{52, 152, 219, 255}, color{155, 89, 182, 255}};
        for (int row = 0; row < board_tiles; ++row) {
            for (int col = 0; col < board_tiles; ++col) {
                const rect tile{col * board_tile, row * board_tile, board_tile, board_tile};
                neutrino::draw_rect_fill(tile, (col + row) % 2 == 0 ? color{28, 32, 46, 255} : color{40, 46, 64, 255});
                if (hash01(col, row + 50) < 0.6f) {
                    const float cx = static_cast <float>(tile.x) + 6.0f;
                    const float cy = static_cast <float>(tile.y) + 6.0f;
                    const std::array <render_pos, 4> diamond{
                        render_pos{cx, cy - 5.0f}, render_pos{cx + 4.0f, cy},
                        render_pos{cx, cy + 5.0f}, render_pos{cx - 4.0f, cy}};
                    const auto which = static_cast <std::size_t>(hash01(col + 7, row) * static_cast <float>(gems.size()));
                    neutrino::fill_polygon(diamond, gems[std::min(which, gems.size() - 1)]);
                }
            }
        }
        neutrino::draw_rect(rect{0, 0, board_pixels, board_pixels}, color{120, 126, 160, 255});
    }

    /// What the board is drawn through, chosen with 1 to 5.
    enum class board_effect { turn, skew, narrow, pinch, wave };

    [[nodiscard]] std::string_view name_of(board_effect e) {
        switch (e) {
            case board_effect::turn: return "1 rotate_3d";
            case board_effect::skew: return "2 skew_horizontal, skew_vertical";
            case board_effect::narrow: return "3 perspective";
            case board_effect::pinch: return "4 pinch_punch";
            case board_effect::wave: return "5 wave_vertical";
        }
        return "";
    }

    // ---- the scene -----------------------------------------------------------------------

    class meshes_scene final : public neutrino::base_scene {
        public:
            meshes_scene()
                : m_back(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_desert(declare_layer({.size = desert_size, .redraw = neutrino::redraw_mode::on_demand})),
                  m_front(declare_layer()) {
                set_compositor([this](neutrino::composition& c) {
                    c.draw_layer(m_back);
                    c.draw_layer(m_desert, {.destination = desert_place});
                    if (m_haze_on) {
                        draw_haze(c);
                    }
                    c.draw_layer(m_front);
                });
            }

            void on_enter() override {
                m_board = neutrino::texture::create(neutrino::dim{board_pixels, board_pixels},
                                                    neutrino::texture_access::target);
                if (m_board) {
                    m_board->compose(draw_board);
                    m_board->on_lost([](neutrino::texture& t) { t.compose(draw_board); });
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::num_1)) m_board_effect = board_effect::turn;
                if (in.pressed(neutrino::key::num_2)) m_board_effect = board_effect::skew;
                if (in.pressed(neutrino::key::num_3)) m_board_effect = board_effect::narrow;
                if (in.pressed(neutrino::key::num_4)) m_board_effect = board_effect::pinch;
                if (in.pressed(neutrino::key::num_5)) m_board_effect = board_effect::wave;
                if (in.pressed(neutrino::key::g)) m_show_grid = !m_show_grid;
                if (in.pressed(neutrino::key::h)) m_haze_on = !m_haze_on;
                if (in.pressed(neutrino::key::space)) m_paused = !m_paused;

                if (m_paused) {
                    return;
                }

                // The effects are the scene's: advance() moves the ones with a speed, the others
                // are set from the time (a double, so it keeps its precision for days).
                m_time += static_cast <double>(dt.count());
                m_flag_phase = std::fmod(m_flag_phase + 0.9f * dt.count(), 1.0f);
                m_flip.advance(dt);
                m_haze.advance(dt);
                m_turn.yaw = 35.0f * swing(0.8);
                m_turn.pitch = 25.0f * swing(0.6);
                m_skew_h.angle = 20.0f * swing(0.9);
                m_skew_v.angle = -10.0f * swing(1.3);
                m_narrow.top = 0.65f + 0.3f * swing(0.8);
                m_pinch.amount = 0.7f * swing(1.1);
                m_ripple.advance(dt);

                // The lens follows the mouse over the map, otherwise a slow loop; its ring stays
                // on the map.
                const neutrino::pointer_state& pointer = in.pointer();
                const bool over_map = pointer.on_screen
                                      && pointer.render.x >= map_place.x && pointer.render.x < map_place.x + map_place.w
                                      && pointer.render.y >= map_place.y && pointer.render.y < map_place.y + map_place.h;
                const render_pos wanted = over_map ? pointer.render
                                                   : render_pos{map_place.x + 96.0f + 62.0f * swing(0.7),
                                                                map_place.y + 64.0f + 30.0f * swing(1.1)};
                m_lens = render_pos{std::clamp(wanted.x, map_place.x + lens_radius, map_place.x + map_place.w - lens_radius),
                                    std::clamp(wanted.y, map_place.y + lens_radius, map_place.y + map_place.h - lens_radius)};
            }

            void render() override {
                if (neutrino::needs_redraw(m_back)) {
                    WITH_LAYER(m_back) {
                        draw_panels();
                    }
                }
                if (neutrino::needs_redraw(m_desert)) {
                    WITH_LAYER(m_desert) {
                        draw_desert();
                    }
                }
                WITH_LAYER(m_front) {
                    draw_flag();
                    draw_card();
                    draw_lens();
                    draw_turned_board();
                }
            }

        private:
            /// sin(@p rate × the time): the swings the effects without a speed follow.
            [[nodiscard]] float swing(double rate) const {
                return static_cast <float>(std::sin(rate * m_time));
            }

            // ---- drawing through a mesh --------------------------------------------------

            /// draw_mesh(), and with G on, the grid as the effects left it: one more effect,
            /// last, keeps a copy of the corners, and their lines are drawn over the mesh.
            template<typename Source>
            void draw_traced(const render_rect& dst, const Source& source,
                             std::initializer_list <neutrino::mesh_effect> effects,
                             const neutrino::mesh_params& params = {}) const {
                if (!m_show_grid) {
                    neutrino::draw_mesh(dst, source, effects, params);
                    return;
                }
                std::vector <neutrino::mesh_effect> traced(effects);
                std::vector <neutrino::vertex> corners;
                int cols = 0;
                traced.emplace_back([&corners, &cols](neutrino::mesh_grid& grid) {
                    corners.assign(grid.corners().begin(), grid.corners().end());
                    cols = grid.cols();
                });
                neutrino::draw_mesh(dst, source, traced, params);
                draw_grid_lines(corners, cols);
            }

            /// The rows and the columns of a grid of @p corners, @p cols cells across.
            static void draw_grid_lines(const std::vector <neutrino::vertex>& corners, int cols) {
                const auto across = static_cast <std::size_t>(cols) + 1;
                const std::size_t down = corners.size() / across;
                const neutrino::line_params thin{.width = 1.0f, .width_gradient = {grid_line}};
                std::vector <render_pos> line;
                for (std::size_t row = 0; row < down; ++row) {
                    line.clear();
                    for (std::size_t col = 0; col < across; ++col) {
                        line.push_back(corners[row * across + col].position);
                    }
                    neutrino::draw_polyline(line, thin);
                }
                for (std::size_t col = 0; col < across; ++col) {
                    line.clear();
                    for (std::size_t row = 0; row < down; ++row) {
                        line.push_back(corners[row * across + col].position);
                    }
                    neutrino::draw_polyline(line, thin);
                }
            }

            // ---- the panels --------------------------------------------------------------

            void draw_panels() const {
                neutrino::draw_rect_fill(rect{0, 0, 640, 360}, background);
                const auto panel = [this](const rect& r, std::string_view caption) {
                    neutrino::draw_rect_fill(r, panel_fill);
                    neutrino::draw_rect(r, frame);
                    neutrino::draw_text(point{r.x + 6, r.y + 6}, caption, m_font, {.color = text_dim});
                };
                panel(flag_panel, "per_corner: a flag");
                panel(card_panel, "rotate_3d: a card flip");
                panel(lens_panel, "per_corner on uv: a lens");
                panel(haze_panel, "wave_horizontal on a layer");
                panel(board_panel, "compose(), then:");
                neutrino::draw_text(point{320, 347}, "1-5 BOARD   G GRID   H HAZE   SPACE PAUSE   ESC BACK", m_font,
                                    {.color = text_bright, .align = neutrino::text_align::center});
            }

            // ---- the flag ----------------------------------------------------------------

            void draw_flag() const {
                neutrino::draw_rect_fill(rect{31, 30, 4, 140}, color{150, 150, 160, 255});   // the pole
                neutrino::fill_polygon(neutrino::ellipse(render_pos{33.0f, 30.0f}, 4.0f, 4.0f), color{230, 196, 80, 255});
                // Each corner moves up and down along a wave that runs away from the pole,
                // more the further from it, and is darker on the slopes facing away.
                const neutrino::mesh_effect flutter = neutrino::per_corner(
                    [phase = m_flag_phase](neutrino::uv_pos place, neutrino::vertex& corner) {
                        const float swing = tau * (1.2f * place.u - phase);
                        corner.position.y += 8.0f * place.u * std::sin(swing);
                        corner.color = darker(corner.color, 1.0f - 0.3f * place.u * (1.0f + std::cos(swing)) / 2.0f);
                    });
                draw_traced(flag_place, m_art.flag(), {flutter}, {.grid = {20, 1}});
            }

            // ---- the card ----------------------------------------------------------------

            void draw_card() const {
                // Its shadow is as wide as the card looks.
                const float looks = std::abs(std::cos(m_flip.yaw * degree));
                neutrino::fill_polygon(neutrino::ellipse(render_pos{316.0f, 166.0f}, 4.0f + 40.0f * looks, 4.0f),
                                       color{0, 0, 0, 110});
                // Turned past 90 degrees, the card shows its back: the back's picture, turned
                // 180 degrees less, so it reads the right way round.
                const bool back = m_flip.yaw > 90.0f && m_flip.yaw < 270.0f;
                neutrino::rotate_3d turn = m_flip;
                if (back) {
                    turn.yaw -= 180.0f;
                }
                draw_traced(card_place, back ? m_art.card_back() : m_art.card_front(), {turn});
            }

            // ---- the lens ----------------------------------------------------------------

            void draw_lens() const {
                // The lens' centre and radius, as fractions of the map: a corner's place.
                const float cu = (m_lens.x - map_place.x) / map_place.w;
                const float cv = (m_lens.y - map_place.y) / map_place.h;
                const neutrino::mesh_effect lens = neutrino::per_corner(
                    [cu, cv](neutrino::uv_pos place, neutrino::vertex& corner) {
                        const float dx = (place.u - cu) * map_place.w;   // render units
                        const float dy = (place.v - cv) * map_place.h;
                        const float d = std::sqrt(dx * dx + dy * dy);
                        if (d >= lens_radius) {
                            return;
                        }
                        const float s = 1.0f / lens_power + (1.0f - 1.0f / lens_power) * (d / lens_radius) * (d / lens_radius);
                        corner.uv = {cu + (corner.uv.u - cu) * s, cv + (corner.uv.v - cv) * s};
                    });
                draw_traced(map_place, m_art.map(), {lens}, {.grid = {48, 32}});
                neutrino::draw_polyline(neutrino::ellipse(m_lens, lens_radius, lens_radius),
                                        {.width = 2.0f, .width_gradient = {color{40, 30, 20, 255}, color{240, 220, 160, 255}}},
                                        neutrino::closed::yes);
            }

            // ---- the desert and its haze -------------------------------------------------

            /// The desert, into its own layer: 292 x 128 pixels, one to a render unit.
            void draw_desert() const {
                const color sky_top{70, 104, 172, 255};
                const color sky_low{244, 196, 146, 255};
                for (int y = 0; y < horizon; ++y) {
                    const float t = static_cast <float>(y) / static_cast <float>(horizon);
                    neutrino::draw_rect_fill(rect{0, y, desert_size.width, 1}, neutrino::lerp(sky_top, sky_low, t));
                }
                neutrino::fill_polygon(neutrino::ellipse(render_pos{214.0f, 34.0f}, 18.0f, 18.0f), color{255, 236, 190, 70});
                neutrino::fill_polygon(neutrino::ellipse(render_pos{214.0f, 34.0f}, 12.0f, 12.0f), color{255, 232, 170, 255});

                const std::array <render_pos, 8> mesa_left{
                    render_pos{0, 70}, render_pos{0, 58}, render_pos{30, 58}, render_pos{36, 51},
                    render_pos{72, 51}, render_pos{78, 62}, render_pos{110, 62}, render_pos{110, 70}};
                const std::array <render_pos, 6> mesa_right{
                    render_pos{186, 70}, render_pos{194, 55}, render_pos{238, 55},
                    render_pos{246, 64}, render_pos{292, 64}, render_pos{292, 70}};
                neutrino::fill_polygon(mesa_left, color{164, 98, 70, 255});
                neutrino::fill_polygon(mesa_right, color{150, 88, 66, 255});

                const color sand_far{226, 182, 122, 255};
                const color sand_near{198, 148, 94, 255};
                for (int y = horizon; y < desert_size.height; ++y) {
                    const float t = static_cast <float>(y - horizon) / static_cast <float>(desert_size.height - horizon);
                    neutrino::draw_rect_fill(rect{0, y, desert_size.width, 1}, neutrino::lerp(sand_far, sand_near, t));
                }

                // The road, narrowing to the horizon, and its centre line in dashes that
                // lengthen and widen toward you.
                const std::array <render_pos, 4> road{
                    render_pos{141, 70}, render_pos{151, 70}, render_pos{236, 128}, render_pos{56, 128}};
                neutrino::fill_polygon(road, color{76, 72, 78, 255});
                for (const auto [from, to] : {std::array{72.0f, 74.0f}, std::array{78.0f, 81.0f}, std::array{88.0f, 93.0f},
                                              std::array{102.0f, 110.0f}, std::array{120.0f, 128.0f}}) {
                    const auto half = [](float y) { return 0.3f + 1.4f * (y - 70.0f) / 58.0f; };
                    const std::array <render_pos, 4> dash{
                        render_pos{146.0f - half(from), from}, render_pos{146.0f + half(from), from},
                        render_pos{146.0f + half(to), to}, render_pos{146.0f - half(to), to}};
                    neutrino::fill_polygon(dash, color{240, 220, 120, 255});
                }

                // Two cacti.
                for (const auto [x, top] : {std::array{40, 84}, std::array{252, 92}}) {
                    const color green{58, 112, 64, 255};
                    neutrino::draw_rect_fill(rect{x, top, 4, 22}, green);
                    neutrino::draw_rect_fill(rect{x - 5, top + 6, 3, 8}, green);
                    neutrino::draw_rect_fill(rect{x - 5, top + 12, 7, 3}, green);
                    neutrino::draw_rect_fill(rect{x + 6, top + 3, 3, 9}, green);
                    neutrino::draw_rect_fill(rect{x + 2, top + 10, 7, 3}, green);
                }
            }

            /// The band round the horizon again, over the desert, from the layer's texture:
            /// each row of the mesh moved sideways along a sine that runs down the band.
            void draw_haze(neutrino::composition& c) const {
                const neutrino::texture* desert = c.texture(m_desert);
                if (desert == nullptr) {
                    return;
                }
                const render_rect band{static_cast <float>(desert_place.x + haze_band.x),
                                       static_cast <float>(desert_place.y + haze_band.y),
                                       static_cast <float>(haze_band.w), static_cast <float>(haze_band.h)};
                neutrino::painter_state clipped = neutrino::get_painter_state();
                clipped.clip = desert_place;
                const auto scope = neutrino::scoped_state(clipped);
                draw_traced(band, *desert, {m_haze}, {.grid = {1, haze_band.h}, .source = haze_band});
            }

            // ---- the board ---------------------------------------------------------------

            void draw_turned_board() const {
                neutrino::draw_text(point{board_panel.x + 6, board_panel.y + 16}, name_of(m_board_effect), m_font,
                                    {.color = text_bright});
                if (!m_board) {
                    return;
                }
                switch (m_board_effect) {
                    case board_effect::turn: draw_traced(board_place, *m_board, {m_turn}); break;
                    case board_effect::skew: draw_traced(board_place, *m_board, {m_skew_h, m_skew_v}); break;
                    case board_effect::narrow: draw_traced(board_place, *m_board, {m_narrow}); break;
                    case board_effect::pinch: draw_traced(board_place, *m_board, {m_pinch}); break;
                    case board_effect::wave: draw_traced(board_place, *m_board, {m_ripple}); break;
                }
            }

            neutrino::layer_id m_back;
            neutrino::layer_id m_desert;
            neutrino::layer_id m_front;
            bios_text m_font;
            art m_art;
            std::optional <neutrino::texture> m_board;

            // The effects.
            float m_flag_phase{0.0f};
            neutrino::rotate_3d m_flip{.pitch = 10.0f, .yaw_speed = 60.0f, .shade = 0.6f};
            render_pos m_lens{map_place.x + 96.0f, map_place.y + 64.0f};
            neutrino::wave_horizontal m_haze{.amplitude = 1.5f, .frequency = 6.0f, .speed = 1.5f};
            neutrino::rotate_3d m_turn{.shade = 0.5f};
            neutrino::skew_horizontal m_skew_h;
            neutrino::skew_vertical m_skew_v;
            neutrino::perspective m_narrow;
            neutrino::pinch_punch m_pinch;
            neutrino::wave_vertical m_ripple{.amplitude = 6.0f, .frequency = 1.0f, .speed = 0.5f};

            board_effect m_board_effect{board_effect::turn};
            double m_time{0.0};
            bool m_show_grid{false};
            bool m_haze_on{true};
            bool m_paused{false};
    };
} // namespace

const tutorials::tutorial tutorials::drawing_15_meshes_and_effects{
    .part = 15,
    .title = "Meshes and Effects",
    .summary = "A flag, a card flip, a lens, heat haze and a turning board",
    .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <meshes_scene>(); }};
