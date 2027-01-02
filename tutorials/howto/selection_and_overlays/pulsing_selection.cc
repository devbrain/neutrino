//
// Neutrino How-to Recipe 42: Pulse a selection
//
// Two selections that breathe with one wave, 0 to 1 and back every 0.8 seconds. On the left, a
// puzzle board with Brix's cursor round one cell: three nested rectangles, the outer one fading
// in while the inner one fades out. On the right, three cities on a field, the middle one
// selected in Warlords' style: a 2-pixel outline whose colour moves between gold and white.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include <tutorials.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>

namespace {
    // Brix's cursor: three rectangles round the cell; the outer and the inner fade in opposite phase.
    void draw_pulsing_cursor(neutrino::rect cell, float seconds, neutrino::color c) {
        // 0..1 and back, every 0.8 s.
        const float wave = 0.5f + 0.5f * std::sin(seconds * 2.0f * std::numbers::pi_v <float> / 0.8f);
        const auto faded = [c](float a) {
            return neutrino::color{c.r, c.g, c.b, static_cast <std::uint8_t>(255.0f * a)};
        };
        neutrino::draw_rect(neutrino::rect{cell.x - 2, cell.y - 2, cell.w + 4, cell.h + 4}, faded(wave));
        neutrino::draw_rect(neutrino::rect{cell.x - 1, cell.y - 1, cell.w + 2, cell.h + 2}, c);
        neutrino::draw_rect(cell, faded(1.0f - wave));
    }

    // Warlords' city selection: a 2-pixel outline, two nested rectangles.
    void draw_selection_outline(neutrino::rect r, neutrino::color c) {
        neutrino::draw_rect(r, c);
        neutrino::draw_rect(neutrino::rect{r.x + 1, r.y + 1, r.w - 2, r.h - 2}, c);
    }

    class pulsing_selection_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
            }

            void render() override {
                draw_board();
                draw_pulsing_cursor(neutrino::rect{board.x + 3 * cell, board.y + 4 * cell, cell, cell}, m_time,
                                    neutrino::colors::yellow);

                draw_cities();
                // The selected city, two tiles by two: its outline brightens and dims with the same wave.
                const float wave = 0.5f + 0.5f * std::sin(m_time * 2.0f * std::numbers::pi_v <float> / 0.8f);
                draw_selection_outline(neutrino::rect{city_x[1], city_y, city_size, city_size},
                                       neutrino::lerp(neutrino::colors::gold, neutrino::colors::white, wave));
            }

        private:
            static constexpr int cell = 24;
            static constexpr neutrino::rect board{40, 60, 8 * cell, 10 * cell};
            static constexpr int city_size = 64;
            static constexpr std::array <int, 3> city_x{360, 440, 520};
            static constexpr int city_y = 150;

            // The gems on the board, a row each: blue, yellow, green, red, or none.
            static constexpr std::array <std::string_view, 10> gems{
                "b..yg..y", ".b.y.g.y", ".yb.gbg.", "b.y.b.g.", "yybbrbyr",
                "gybyrbgy", "yrrygyyb", "gybgyygr", "yb.gbbrg", "gbryrgyy"};
            static constexpr neutrino::rect field{330, 110, 290, 150};
            static constexpr neutrino::color stone{170, 170, 165, 255};
            static constexpr neutrino::color mortar{120, 120, 115, 255};
            static constexpr neutrino::color wood{90, 60, 30, 255};

            // A puzzle board: a dark well, and a gem in each full cell, lit from the top left.
            void draw_board() const {
                neutrino::draw_rect_fill(neutrino::rect{board.x - 4, board.y - 4, board.w + 8, board.h + 8},
                                         neutrino::color{28, 30, 48, 255});
                for (int row = 0; row < 10; ++row) {
                    for (int col = 0; col < 8; ++col) {
                        const char letter = gems[static_cast <std::size_t>(row)][static_cast <std::size_t>(col)];
                        const neutrino::color c = gem_color(letter);
                        if (c.a == 0) {
                            continue;
                        }
                        const int x = board.x + col * cell;
                        const int y = board.y + row * cell;
                        const neutrino::rect gem{x + 3, y + 3, cell - 6, cell - 6};
                        neutrino::draw_rect_fill(gem, c);
                        neutrino::draw_rect_fill(neutrino::rect{gem.x + 2, gem.y + 2, 6, 3}, c.adjust_brightness(1.5f));
                        neutrino::draw_rect(gem, c.adjust_brightness(0.6f));
                    }
                }
            }

            [[nodiscard]] static neutrino::color gem_color(char g) {
                switch (g) {
                    case 'b': return {60, 120, 230, 255};
                    case 'y': return {230, 200, 50, 255};
                    case 'g': return {60, 170, 80, 255};
                    case 'r': return {220, 60, 50, 255};
                    default: return {0, 0, 0, 0};
                }
            }

            // Three cities on a field of grass, each roofed and flagged in its owner's colour.
            void draw_cities() const {
                neutrino::draw_rect_fill(field, neutrino::color{70, 140, 60, 255});
                draw_city(city_x[0], neutrino::color{200, 40, 40, 255});
                draw_city(city_x[1], neutrino::color{50, 90, 210, 255});
                draw_city(city_x[2], neutrino::color{220, 180, 40, 255});
            }

            // A city, two tiles by two: a wall between two towers, a roof over the gate, a flag on
            // each tower.
            static void draw_city(int x, neutrino::color owner) {
                const int y = city_y;
                draw_stones(neutrino::rect{x + 4, y + 20, 14, 38});     // the towers
                draw_stones(neutrino::rect{x + 46, y + 20, 14, 38});
                draw_stones(neutrino::rect{x + 16, y + 30, 32, 28});    // the wall
                for (const int tower : {x + 4, x + 46}) {
                    neutrino::draw_rect_fill(neutrino::rect{tower, y + 16, 4, 4}, stone);      // battlements
                    neutrino::draw_rect_fill(neutrino::rect{tower + 10, y + 16, 4, 4}, stone);
                    // The flagpole, and the flag.
                    const int pole = tower + 7;
                    neutrino::draw_line(neutrino::point{pole, y + 4}, neutrino::point{pole, y + 19}, wood);
                    neutrino::draw_triangle_fill(neutrino::point{pole + 1, y + 4}, neutrino::point{pole + 8, y + 7},
                                                 neutrino::point{pole + 1, y + 10}, owner);
                }
                const neutrino::point eaves_left{x + 16, y + 30};
                const neutrino::point top{x + 32, y + 14};
                const neutrino::point eaves_right{x + 48, y + 30};
                neutrino::draw_triangle_fill(eaves_left, top, eaves_right, owner);             // the roof
                neutrino::draw_triangle(eaves_left, top, eaves_right, neutrino::colors::black);
                neutrino::draw_rect_fill(neutrino::rect{x + 27, y + 42, 10, 16}, wood);   // the gate
            }

            // A block of stone: grey, a line of mortar every 5 pixels, a black edge.
            static void draw_stones(neutrino::rect r) {
                neutrino::draw_rect_fill(r, stone);
                for (int line = r.y + 5; line < r.y + r.h - 1; line += 5) {
                    neutrino::draw_line(neutrino::point{r.x + 1, line}, neutrino::point{r.x + r.w - 2, line}, mortar);
                }
                neutrino::draw_rect(r, neutrino::colors::black);
            }

            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 42,
        .title = "Pulse a selection",
        .summary = "A cursor and a city outline that breathe",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <pulsing_selection_scene>();
        }}};
}
