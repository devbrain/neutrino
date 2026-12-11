//
// Neutrino Drawing Tutorial 14: A UI Panel
//
// A scrolling world map with a Windows 3.1-style side panel (render_model.md R59). The panel
// is a UI the scene declares as it declares layers, laid out in units of two render pixels:
// 1. The map     -- 64 x 48 tiles drawn onto a layer of the world's size when it starts and when
//                   a mark is added; its style's source picks the part in view. A click on the
//                   map scrolls there; a click on the panel never reaches the map.
// 2. The panel   -- a ui_view class: a minimap kept on an on-demand layer and shown by its
//                   layer_id, a text field, bevelled buttons with icons from an atlas (custom
//                   widgets drawn on their canvas), a list of marks; its title in a font of its
//                   own.
// 3. A compass   -- painter drawing inside a widget (draw_in): a needle pointing at the mark you
//                   chose.
// 4. Info        -- a window render() adds inline with WITH_UI: the tile under the mouse.
//
// Controls: click the map or the minimap to scroll there, arrows scroll, type a name and press
// Enter or "Mark here" to mark the middle of the view, click a mark to choose it, M shows or
// hides the minimap and the compass, Escape quits. While the text field has the keyboard, the keys are the field's: M
// types an "m" and Escape is the field's; click the map to leave the field.
//

#include <neutrino/application.hh>
#include <neutrino/input/action.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/ui/ui.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/texture_atlas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/composition.hh>
#include <neutrino/video/painter/draw_curves.hh>
#include <neutrino/video/painter/draw_lines.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>

#include <neutrino/entry_point.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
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

    // The world: 64 x 48 tiles of 16 pixels.
    constexpr int tile = 16;
    constexpr int columns = 64;
    constexpr int rows = 48;
    constexpr int world_width = columns * tile;
    constexpr int world_height = rows * tile;

    // The UI: units of 2 render pixels, 320 x 180 of them. The panel takes the right 112 units;
    // the map shows in the 416 render pixels left of it.
    constexpr float ui_scale = 2.0f;
    constexpr nkx::rect panel_bounds{208, 0, 112, 180};
    constexpr int map_view_width = logical_width - static_cast <int>(panel_bounds.w * ui_scale);
    constexpr int map_view_height = logical_height;

    // Windows 3.1's colours.
    constexpr color win_black{0, 0, 0, 255};
    constexpr color win_white{255, 255, 255, 255};
    constexpr color win_face{192, 192, 192, 255};
    constexpr color win_shadow{128, 128, 128, 255};
    constexpr color win_navy{0, 0, 128, 255};
    constexpr color needle_red{200, 30, 30, 255};

    // ---- fonts ---------------------------------------------------------------------------

    /// A BIOS font, registered while this lives; it converts to the font_id that draw_text()
    /// and the UI take.
    class bios_text {
        public:
            explicit bios_text(neutrino::bios_font which)
                : m_font(neutrino::register_font(which, neutrino::atlas_texture_format::automatic,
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

    // ---- the world -----------------------------------------------------------------------

    enum class terrain : std::uint8_t { sea, grass, forest, hills, town };
    constexpr std::size_t terrain_count = 5;

    [[nodiscard]] std::string_view name_of(terrain t) {
        constexpr std::array <std::string_view, terrain_count> names{"Sea", "Grass", "Forest", "Hills", "Town"};
        return names[static_cast <std::size_t>(t)];
    }

    /// A pseudo-random number in [0, 1) for a lattice point.
    [[nodiscard]] float hash01(int x, int y) {
        std::uint32_t h = static_cast <std::uint32_t>(x) * 374761393u + static_cast <std::uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13u)) * 1274126177u;
        h ^= h >> 16u;
        return static_cast <float>(h >> 8u) / 16777216.0f;
    }

    /// Value noise: hash01() at the lattice points, blended smoothly between them.
    [[nodiscard]] float noise(float x, float y) {
        const float fx = std::floor(x);
        const float fy = std::floor(y);
        const int x0 = static_cast <int>(fx);
        const int y0 = static_cast <int>(fy);
        const float tx = x - fx;
        const float ty = y - fy;
        const float sx = tx * tx * (3.0f - 2.0f * tx);
        const float sy = ty * ty * (3.0f - 2.0f * ty);
        const float top = std::lerp(hash01(x0, y0), hash01(x0 + 1, y0), sx);
        const float bottom = std::lerp(hash01(x0, y0 + 1), hash01(x0 + 1, y0 + 1), sx);
        return std::lerp(top, bottom, sy);
    }

    /// An island: noise for height, lowered towards the edges.
    [[nodiscard]] terrain terrain_at(int column, int row) {
        const float c = static_cast <float>(column);
        const float r = static_cast <float>(row);
        const float dx = c / static_cast <float>(columns) - 0.5f;
        const float dy = r / static_cast <float>(rows) - 0.5f;
        const float height = 0.65f * noise(c / 7.0f, r / 7.0f) + 0.35f * noise(c / 3.0f + 17.0f, r / 3.0f + 5.0f)
                             - 2.4f * (dx * dx + dy * dy) + 0.2f;
        if (height < 0.38f) {
            return terrain::sea;
        }
        if (height < 0.55f) {
            return hash01(column + 101, row + 7) < 0.04f ? terrain::town : terrain::grass;
        }
        return height < 0.68f ? terrain::forest : terrain::hills;
    }

    /// A mark the player left on the map, at the middle of a tile (world pixels).
    struct mark {
        std::string name;
        point at;
    };

    /// What the scene, its panel and its info window share.
    struct explorer {
        std::vector <terrain> tiles = make_tiles();
        render_pos camera{300.0f, 200.0f}; ///< The world pixel at the view's top left.
        render_pos target{300.0f, 200.0f}; ///< Where the camera is going.
        std::vector <mark> marks;
        std::optional <std::size_t> chosen;
        std::optional <point> hovered;     ///< The tile under the mouse, when it is over the map.
        bool minimap = true;
        bool marks_changed = false;

        [[nodiscard]] terrain at(point t) const {
            return tiles[static_cast <std::size_t>(t.y * columns + t.x)];
        }

        /// The world pixel at the view's top left as it is drawn: the camera rounded once, so
        /// the map, the minimap's rectangle, the marks and the clicks agree.
        [[nodiscard]] point view_origin() const {
            return {static_cast <int>(std::lround(camera.x)), static_cast <int>(std::lround(camera.y))};
        }

        /// The world pixel at the middle of the map's view.
        [[nodiscard]] point view_centre() const {
            const point o = view_origin();
            return {o.x + map_view_width / 2, o.y + map_view_height / 2};
        }

        /// Scrolls so that world pixel @p p comes to the middle of the view, as far as the world goes.
        void go_to(render_pos p) {
            target = {std::clamp(p.x - map_view_width / 2.0f, 0.0f, static_cast <float>(world_width - map_view_width)),
                      std::clamp(p.y - map_view_height / 2.0f, 0.0f, static_cast <float>(world_height - map_view_height))};
        }

        void add_mark(std::string name) {
            const point c = view_centre();
            const point at{c.x / tile * tile + tile / 2, c.y / tile * tile + tile / 2};
            if (name.empty()) {
                name = "Mark " + std::to_string(marks.size() + 1);
            }
            marks.push_back({std::move(name), at});
            chosen = marks.size() - 1;
            marks_changed = true;
        }

        private:
            static std::vector <terrain> make_tiles() {
                std::vector <terrain> out;
                out.reserve(static_cast <std::size_t>(columns * rows));
                for (int r = 0; r < rows; ++r) {
                    for (int c = 0; c < columns; ++c) {
                        out.push_back(terrain_at(c, r));
                    }
                }
                return out;
            }
    };

    // ---- pictures ------------------------------------------------------------------------

    /// A @p size x @p size picture whose pixel (x, y) is paint(x, y).
    template<typename Paint>
    [[nodiscard]] neutrino::image picture(int size, Paint paint) {
        auto b = neutrino::rgba_image_builder(neutrino::dim{size, size});
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                b.set(x, y, paint(x, y));
            }
        }
        return std::move(b).build();
    }

    [[nodiscard]] color grass_at(int x, int y) {
        return hash01(x + 40, y + 9) < 0.12f ? color{112, 184, 76, 255} : color{78, 150, 62, 255};
    }

    /// The pictures, in terrain order, then the flag: 16 x 16 tiles and an 8 x 8 icon.
    [[nodiscard]] neutrino::image_atlas build_art() {
        neutrino::image_bank bank;
        bank.entries.push_back({picture(tile, [](int x, int y) {
            const bool wave = y % 4 == 1 && (x + 2 * (y / 4)) % 8 < 3;
            return wave ? color{92, 142, 214, 255} : color{36, 84, 160, 255};
        }), 0});
        bank.entries.push_back({picture(tile, grass_at), 1});
        bank.entries.push_back({picture(tile, [](int x, int y) {
            const auto in_tree = [&](int cx, int cy) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= 12; };
            if (in_tree(5, 6) || in_tree(11, 9)) {
                return color{24, 92, 40, 255};
            }
            if ((x == 5 && y > 9 && y < 13) || (x == 11 && y > 12 && y < 15)) {
                return color{92, 62, 36, 255};
            }
            return grass_at(x, y);
        }), 2});
        bank.entries.push_back({picture(tile, [](int x, int y) {
            const int peak = std::abs(x - 7);
            if (y > 3 + peak && y < 14) {
                return x < 7 ? color{172, 146, 98, 255} : color{132, 104, 66, 255};
            }
            return color{150, 126, 80, 255};
        }), 3});
        bank.entries.push_back({picture(tile, [](int x, int y) {
            if (y >= 3 && y <= 7 && std::abs(x - 8) <= y - 2) {
                return color{180, 50, 40, 255};              // the roof
            }
            if (y >= 8 && y <= 13 && x >= 4 && x <= 12) {
                return x >= 7 && x <= 9 && y >= 10 ? color{92, 62, 36, 255} : color{224, 214, 184, 255};
            }
            return grass_at(x, y);
        }), 4});
        bank.entries.push_back({picture(8, [](int x, int y) {
            if (x == 1) {
                return win_black;                            // the pole
            }
            if (x >= 2 && x <= 6 && y <= 3) {
                return color{220, 30, 30, 255};              // the cloth
            }
            return color{0, 0, 0, 0};
        }), 5});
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

            [[nodiscard]] neutrino::atlas_address of(terrain t) const {
                return m_pictures[static_cast <std::size_t>(t)];
            }

            [[nodiscard]] neutrino::atlas_address flag() const {
                return m_pictures[terrain_count];
            }

        private:
            explicit art(neutrino::image_atlas atlas)
                : m_pictures(addresses(atlas)),
                  m_atlas(neutrino::register_atlas(std::move(atlas), neutrino::atlas_texture_format::rgba,
                                                   neutrino::texture_filter::nearest, [] { return build_art(); })) {
            }

            static std::vector <neutrino::atlas_address> addresses(const neutrino::image_atlas& atlas) {
                std::vector <neutrino::atlas_address> out;
                for (std::size_t i = 0; i <= terrain_count; ++i) {
                    out.push_back(atlas.address(i));
                }
                return out;
            }

            std::vector <neutrino::atlas_address> m_pictures;
            neutrino::atlas_id m_atlas;
    };

    // ---- the Windows 3.1 look ------------------------------------------------------------

    /// The colours Nuklear's style is built from: grey faces, black text and lines, white fields.
    [[nodiscard]] nkx::color_table win31_colors() {
        nkx::color_table t = nkx::theme_colors(nkx::theme_preset::white);
        using nkx::style_color;
        for (const style_color c : {style_color::window, style_color::button, style_color::button_hover,
                                    style_color::tab_header, style_color::scrollbar_cursor,
                                    style_color::scrollbar_cursor_hover, style_color::select}) {
            t[c] = win_face;
        }
        for (const style_color c : {style_color::text, style_color::border, style_color::edit_cursor,
                                    style_color::toggle_cursor}) {
            t[c] = win_black;
        }
        for (const style_color c : {style_color::edit, style_color::toggle, style_color::property,
                                    style_color::combo, style_color::scrollbar}) {
            t[c] = win_white;
        }
        t[style_color::button_active] = win_shadow;
        t[style_color::scrollbar_cursor_active] = win_shadow;
        t[style_color::header] = win_navy;
        t[style_color::select_active] = win_navy;
        return t;
    }

    /// The toolkit's window frames: a navy caption with white text, black frame lines.
    [[nodiscard]] nkx::ui::theme win31_theme() {
        nkx::ui::theme t;
        t.caption_active = win_navy;
        t.caption_inactive = win_white;
        t.caption_text_active = win_white;
        t.caption_text_inactive = win_black;
        t.frame = win_black;
        return t;
    }

    /// A Windows 3.1 push button: a new widget, so an nkx::custom_widget drawn on its canvas. A black
    /// border, a white highlight and a grey shadow one unit wide, which sink while it is held;
    /// @p icon is an atlas picture, passed as it is.
    bool bevel_button(nkx::context_ref ctx, const neutrino::atlas_address& icon, std::string_view text) {
        const nkx::custom_widget_result w = nkx::custom_widget(ctx);
        if (w.visible) {
            const nkx::canvas c = w.canvas();
            const float width = w.bounds.w;
            const float height = w.bounds.h;
            const bool down = w.active && w.hovered;
            c.fill_rect(nkx::rect{0, 0, width, height}, win_face);
            c.stroke_rect(nkx::rect{0, 0, width, height}, win_black);
            // A line names the units it covers, as draw_line names pixels: these run along row 1
            // and column 1, and along the last row and column inside the border.
            const color light = down ? win_shadow : win_white;
            c.line(nkx::point{1, 1}, nkx::point{width - 2, 1}, light);
            c.line(nkx::point{1, 1}, nkx::point{1, height - 2}, light);
            if (!down) {
                c.line(nkx::point{1, height - 2}, nkx::point{width - 2, height - 2}, win_shadow);
                c.line(nkx::point{width - 2, 1}, nkx::point{width - 2, height - 2}, win_shadow);
            }
            const float sink = down ? 1.0f : 0.0f;
            c.image(nkx::rect{3 + sink, std::floor((height - 8) / 2) + sink, 8, 8}, icon);
            c.text({.align = nkx::align::left | nkx::align::middle},
                   nkx::rect{14 + sink, sink, width - 16, height}, win_black, text);
        }
        return w.clicked;
    }

    // ---- the compass ---------------------------------------------------------------------

    /// Painter drawing for draw_in(): a compass in @p cell (render pixels of the widget's
    /// target), its needle along @p bearing (radians, 0 east, clockwise as y grows down).
    void draw_compass(const rect& cell, std::optional <float> bearing) {
        const float r = static_cast <float>(std::min(cell.w, cell.h)) / 2.0f - 1.0f;
        const render_pos c{static_cast <float>(cell.w) / 2.0f, static_cast <float>(cell.h) / 2.0f};
        neutrino::fill_polygon(neutrino::ellipse(c, r, r), win_black);
        neutrino::fill_polygon(neutrino::ellipse(c, r - 2.0f, r - 2.0f), color{236, 226, 196, 255});
        for (int i = 0; i < 4; ++i) {
            const float a = static_cast <float>(i) * std::numbers::pi_v <float> / 2.0f;
            const render_pos outer{c.x + std::cos(a) * (r - 2.0f), c.y + std::sin(a) * (r - 2.0f)};
            const render_pos inner{c.x + std::cos(a) * (r - 6.0f), c.y + std::sin(a) * (r - 6.0f)};
            neutrino::line_params tick;
            tick.width = 2.0f;
            tick.width_gradient = {win_shadow};
            neutrino::draw_line(inner, outer, tick);
        }
        if (bearing) {
            const float dx = std::cos(*bearing);
            const float dy = std::sin(*bearing);
            const float length = r - 5.0f;
            const render_pos tip{c.x + dx * length, c.y + dy * length};
            const render_pos tail{c.x - dx * length, c.y - dy * length};
            const render_pos left{c.x - dy * 3.0f, c.y + dx * 3.0f};
            const render_pos right{c.x + dy * 3.0f, c.y - dx * 3.0f};
            neutrino::fill_polygon(std::array{tip, left, right}, needle_red);
            neutrino::fill_polygon(std::array{tail, right, left}, win_navy);
        }
        neutrino::fill_polygon(neutrino::ellipse(c, 2.0f, 2.0f), win_black);
    }

    // ---- the panel -----------------------------------------------------------------------

    /// The side panel: a view the scene keeps and shows. build() describes its window from the
    /// explorer's state once per frame, before the scene's render(), and its clicks change that
    /// state there.
    class explorer_panel final : public neutrino::ui_view {
        public:
            explorer_panel(explorer& state, const art& pictures, neutrino::font_id title_font,
                           neutrino::layer_id minimap)
                : m_state(state),
                  m_art(pictures),
                  m_title_font(title_font),
                  m_minimap(minimap) {
            }

            void build(neutrino::ui_frame& ui) override {
                nkx_ui_window(ui, "Explorer", m_window,
                              {.title = "Explorer", .buttons = nkx::ui::caption_buttons::none, .movable = false}) {
                    const nkx::context_ref ctx = ui;
                    if (m_state.minimap) {
                        nkx_row(ctx, static_cast <float>(rows), nkx::px(static_cast <float>(columns)), nkx::fill) {
                            minimap(ctx);
                            // A widget the painter draws into, at once: a texture the cell's size
                            // in render pixels, shown where the widget is.
                            const nkx::custom_widget_result compass = nkx::custom_widget(ctx);
                            ui.draw_in(compass, [this](const rect& cell) { draw_compass(cell, bearing()); });
                        }
                    }
                    nkx_row(ctx, 16, 1) {
                        nkx_font_scope(ctx, m_title_font) {
                            nkx::label(ctx, "Marks");
                        }
                    }
                    // A field is its text's height, its padding and its border: 8 + 2 * 2 + 2 * 1
                    // units with Windows 3.1's tight padding, for this field only. A name is as
                    // long as a mark's button shows.
                    bool commit = false;
                    nkx_row(ctx, 14, 1) {
                        nkx_style_override(nkx::style(ctx).edit.padding, nkx::point{2, 2}) {
                            const nkx::edit_result field = nkx::edit(
                                ctx, {.flags = nkx::edit_field | nkx::edit_flags::commit_on_enter, .max_length = 8},
                                m_name);
                            commit = field.committed;
                        }
                    }
                    nkx_row(ctx, 14, 1) {
                        if (bevel_button(ctx, m_art.flag(), "Mark here") || commit) {
                            m_state.add_mark(std::exchange(m_name, std::string{}));
                        }
                    }
                    marks_list(ctx);
                }
            }

        private:
            /// The marks, a button each, in a list that scrolls. Windows 3.1's list: tight rows,
            /// a thumb outlined in black, and no room kept for a horizontal scroll bar, which a
            /// list whose rows fill its width never shows.
            void marks_list(nkx::context_ref ctx) {
                auto& style = nkx::style(ctx);
                const nkx::style_override thumb_outline(style.scrollv.border_cursor, 1.0f);
                const nkx::style_override thumb_colour(style.scrollv.cursor_border_color, win_black);
                const nkx::style_override bars(style.window.scrollbar_size, nkx::point{8, 0});
                const nkx::style_override padding(style.window.group_padding, nkx::point{2, 2});
                const nkx::style_override spacing(style.window.spacing, nkx::point{4, 2});
                nkx_row(ctx, nkx::remaining_height(ctx), 1) {
                    nkx_group(ctx, "marks", nkx::group_flags::border) {
                        for (std::size_t i = 0; i < m_state.marks.size(); ++i) {
                            nkx_row(ctx, 12, 1) {
                                if (bevel_button(ctx, m_art.flag(), m_state.marks[i].name)) {
                                    m_state.chosen = i;
                                    const point at = m_state.marks[i].at;
                                    m_state.go_to({static_cast <float>(at.x), static_cast <float>(at.y)});
                                }
                            }
                        }
                    }
                }
            }

            /// The minimap layer, one pixel a tile, shown by its layer_id; the view's rectangle
            /// drawn over it. Pressing on it scrolls the map there.
            void minimap(nkx::context_ref ctx) {
                const nkx::custom_widget_result w = nkx::custom_widget(ctx);
                if (w.visible) {
                    const nkx::canvas c = w.canvas();
                    c.image(nkx::rect{0, 0, columns, rows}, m_minimap);
                    const point origin = m_state.view_origin();
                    c.stroke_rect(nkx::rect{static_cast <float>(origin.x / tile), static_cast <float>(origin.y / tile),
                                            static_cast <float>(map_view_width / tile),
                                            static_cast <float>(map_view_height / tile)},
                                  win_white);
                }
                if (w.active) {
                    const nkx::point at = nkx::input(ctx).mouse_position();
                    m_state.go_to({(at.x - w.bounds.x) * tile, (at.y - w.bounds.y) * tile});
                }
            }

            /// From the middle of the view towards the chosen mark.
            [[nodiscard]] std::optional <float> bearing() const {
                if (!m_state.chosen) {
                    return std::nullopt;
                }
                const point from = m_state.view_centre();
                const point to = m_state.marks[*m_state.chosen].at;
                if (std::abs(to.x - from.x) < tile && std::abs(to.y - from.y) < tile) {
                    return std::nullopt;                       // there already
                }
                return std::atan2(static_cast <float>(to.y - from.y), static_cast <float>(to.x - from.x));
            }

            explorer& m_state;
            const art& m_art;
            neutrino::font_id m_title_font;
            neutrino::layer_id m_minimap;
            nkx::ui::window_state m_window{.bounds = panel_bounds};
            std::string m_name;
    };

    // ---- the scene -----------------------------------------------------------------------

    class map_scene final : public neutrino::base_scene {
        public:
            map_scene()
                : m_world(declare_layer({.size = neutrino::dim{world_width, world_height},
                                         .redraw = neutrino::redraw_mode::on_demand})),
                  m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_minimap(declare_layer({.size = neutrino::dim{columns, rows},
                                           .redraw = neutrino::redraw_mode::on_demand})),
                  m_ui(declare_ui({.scale = ui_scale,
                                   .font = neutrino::ui_font{m_small},
                                   .colors = win31_colors(),
                                   .theme = win31_theme()})),
                  m_panel(m_state, m_art, m_title, m_minimap) {
                ui(m_ui).show(m_panel);
                // The minimap layer is only an image in the panel: the scene's picture is the
                // world, the key bar and the UI.
                set_compositor([this](neutrino::composition& c) {
                    c.draw_layer(m_world);
                    c.draw_layer(m_keys);
                    c.draw_layer(ui(m_ui).layer());
                });
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                const float seconds = dt.count();
                // A press the panel took is not in the snapshot; one on the map is. The pointer is
                // on the screen over the letterbox bars too, and a drag that began on the map
                // keeps it over the panel: the map is its own rectangle of render space.
                const auto& pointer = in.pointer();
                const point origin = m_state.view_origin();
                const render_pos on_world{pointer.render.x + static_cast <float>(origin.x),
                                          pointer.render.y + static_cast <float>(origin.y)};
                const bool on_map = pointer.on_screen && pointer.render.x >= 0.0f && pointer.render.y >= 0.0f &&
                                    pointer.render.x < static_cast <float>(map_view_width) &&
                                    pointer.render.y < static_cast <float>(map_view_height);
                if (in.pressed(neutrino::mouse_button::left) && on_map) {
                    m_state.go_to(on_world);
                }
                // So are the arrows, unless the text field has the keyboard.
                const float step = 360.0f * seconds;
                const auto held = [&](neutrino::key k) { return in.held(k) ? step : 0.0f; };
                const float dx = held(neutrino::key::right) - held(neutrino::key::left);
                const float dy = held(neutrino::key::down) - held(neutrino::key::up);
                if (dx != 0.0f || dy != 0.0f) {
                    m_state.go_to({m_state.target.x + map_view_width / 2.0f + dx,
                                   m_state.target.y + map_view_height / 2.0f + dy});
                }
                const float ease = std::min(1.0f, 10.0f * seconds);
                m_state.camera.x += (m_state.target.x - m_state.camera.x) * ease;
                m_state.camera.y += (m_state.target.y - m_state.camera.y) * ease;

                m_state.hovered.reset();
                if (on_map) {
                    const point t{static_cast <int>(std::floor(on_world.x / tile)),
                                  static_cast <int>(std::floor(on_world.y / tile))};
                    if (t.x >= 0 && t.x < columns && t.y >= 0 && t.y < rows) {
                        m_state.hovered = t;
                    }
                }
            }

            void render() override {
                if (m_state.marks_changed || neutrino::needs_redraw(m_world)) {
                    WITH_LAYER(m_world) {
                        draw_world();
                    }
                }
                if (m_state.marks_changed || neutrino::needs_redraw(m_minimap)) {
                    WITH_LAYER(m_minimap) {
                        draw_minimap();
                    }
                }
                m_state.marks_changed = false;
                if (neutrino::needs_redraw(m_keys)) {
                    WITH_LAYER(m_keys) {
                        draw_keys();
                    }
                }
                // A layer with a size of its own is stretched over the screen unless its style
                // says otherwise: here its source is the part in view, in the layer's pixels,
                // and its destination the map's place.
                neutrino::layer_style& world = style_of(m_world);
                const point origin = m_state.view_origin();
                world.source = rect{origin.x, origin.y, map_view_width, map_view_height};
                world.destination = rect{0, 0, map_view_width, map_view_height};
                // An inline window, added to the frame the panel was built into.
                WITH_UI(m_ui, ui) {
                    info_window(ui);
                }
            }

        private:
            void draw_world() const {
                for (int r = 0; r < rows; ++r) {
                    for (int c = 0; c < columns; ++c) {
                        neutrino::draw_picture(point{c * tile, r * tile}, m_art.of(m_state.at(point{c, r})));
                    }
                }
                for (const mark& m : m_state.marks) {
                    neutrino::draw_picture(point{m.at.x - 2, m.at.y - 8}, m_art.flag());
                    neutrino::draw_text(point{m.at.x + 7, m.at.y - 7}, m.name, m_small, {.color = win_black});
                    neutrino::draw_text(point{m.at.x + 6, m.at.y - 8}, m.name, m_small, {.color = win_white});
                }
            }

            void draw_minimap() const {
                constexpr std::array <color, terrain_count> colours{
                    color{36, 84, 160, 255}, color{78, 150, 62, 255}, color{24, 92, 40, 255},
                    color{150, 126, 80, 255}, color{200, 60, 48, 255}};
                for (int r = 0; r < rows; ++r) {
                    for (int c = 0; c < columns; ++c) {
                        const auto t = static_cast <std::size_t>(m_state.at(point{c, r}));
                        neutrino::draw_rect_fill(rect{c, r, 1, 1}, colours[t]);
                    }
                }
                for (const mark& m : m_state.marks) {
                    neutrino::draw_rect_fill(rect{m.at.x / tile, m.at.y / tile, 1, 1}, win_white);
                }
            }

            void draw_keys() const {
                neutrino::draw_rect_fill(rect{0, logical_height - 14, map_view_width, 14}, color{0, 0, 0, 160});
                neutrino::draw_text(point{4, logical_height - 11}, "CLICK/ARROWS SCROLL  M MINIMAP  ESC QUIT",
                                    m_small, {.color = win_white});
            }

            /// The tile under the mouse, its picture an image from the atlas.
            void info_window(neutrino::ui_frame& ui) const {
                const nkx::context_ref ctx = ui;
                nkx_window(ctx, "Info", nkx::rect{4, 4, 124, 18},
                           nkx::window_flags::border | nkx::window_flags::no_scrollbar) {
                    nkx_row(ctx, 8, nkx::px(8), nkx::fill) {
                        if (m_state.hovered) {
                            const point t = *m_state.hovered;
                            const terrain here = m_state.at(t);
                            nkx::image(ctx, m_art.of(here));
                            nkx::label(ctx, std::string(name_of(here)) + " " + std::to_string(t.x) + "," +
                                            std::to_string(t.y));
                        } else {
                            nkx::image(ctx, m_art.flag());
                            nkx::label(ctx, std::to_string(m_state.marks.size()) + " marks");
                        }
                    }
                }
            }

            bios_text m_small{neutrino::bios_font::cga_8x8};
            bios_text m_title{neutrino::bios_font::vga_8x16};
            art m_art;
            explorer m_state;
            neutrino::layer_id m_world;
            neutrino::layer_id m_keys;
            neutrino::layer_id m_minimap;
            neutrino::ui_id m_ui;
            explorer_panel m_panel;
            /// M shows or hides the minimap, except while a text field has the keyboard: there
            /// it types an "m".
            neutrino::global_action m_toggle_minimap{
                "Minimap", {neutrino::key::m}, [this] { m_state.minimap = !m_state.minimap; }};
    };

    class tutorial_app final : public neutrino::application {
        neutrino::global_action m_quit{"Quit", {neutrino::key::escape}, [this] { quit(); }};

        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <map_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 14: A UI Panel";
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
