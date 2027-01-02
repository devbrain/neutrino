//
// How-to > Screens and transitions, recipe 67: Split the screen between two players
//
// Two views of one world side by side, each a layer of its own on its half of the screen, each
// drawn through its own camera, which follows its player: a ghost on the left, a creature on the
// right. A click in either view drops a coin on the world point under it, and both views show it.
//
// Controls: player 1 walks with W A S D, player 2 with the arrows; a click drops a coin; Escape
// goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include "tiles.hh"
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>

namespace {
    using namespace stage;
    using namespace tiles;

    constexpr int map_w = 64;   // tiles
    constexpr int map_h = 48;

    // The tile at column tx, row ty of the map: water round the edge, earth inside, and here and
    // there a gem block, where a hash of the place says so. The same place gives the same tile on
    // every run, and the hash scatters the gems without a pattern the eye picks out.
    [[nodiscard]] std::size_t tile_at(int tx, int ty) {
        if (tx == 0 || ty == 0 || tx == map_w - 1 || ty == map_h - 1) {
            return water_tile;
        }
        const unsigned hash = (static_cast <unsigned>(tx) * 73856093u) ^ (static_cast <unsigned>(ty) * 19349663u);
        switch (hash % 29u) {
            case 0:
                return red_gem_tile;
            case 1:
                return blue_gem_tile;
            default:
                return dirt_tile;
        }
    }

    // Moves `who` by the keys held, at 80 world units a second, and keeps it on the earth.
    void walk(neutrino::world_pos& who, const neutrino::input_snapshot& in, float seconds,
              neutrino::key up, neutrino::key left, neutrino::key down, neutrino::key right) {
        const float step = 80.0f * seconds;
        if (in.held(up)) {
            who.y -= step;
        }
        if (in.held(down)) {
            who.y += step;
        }
        if (in.held(left)) {
            who.x -= step;
        }
        if (in.held(right)) {
            who.x += step;
        }
        who.x = std::clamp(who.x, 24.0f, 16.0f * map_w - 24.0f);
        who.y = std::clamp(who.y, 24.0f, 16.0f * map_h - 24.0f);
    }

    class split_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::mouse_button::left)) {
                    drop_coin(in.pointer().render);
                }
                const float seconds = dt.count();
                walk(m_one, in, seconds, neutrino::key::w, neutrino::key::a, neutrino::key::s, neutrino::key::d);
                walk(m_two, in, seconds, neutrino::key::up, neutrino::key::left, neutrino::key::down,
                     neutrino::key::right);
                m_left.target = m_one;     // each view follows its player
                m_right.target = m_two;
            }

            void render() override {
                WITH_LAYER(m_left_view) {
                    draw_world(m_left);
                }
                WITH_LAYER(m_right_view) {
                    draw_world(m_right);
                }
                WITH_LAYER(m_hud) {
                    neutrino::draw_rect_fill(neutrino::rect{screen_w / 2 - 2, 0, 4, screen_h},
                                             neutrino::colors::black);
                    neutrino::draw_text(neutrino::point{12, 10}, "PLAYER 1", m_font);
                    neutrino::draw_text(neutrino::point{screen_w / 2 + 12, 10}, "PLAYER 2", m_font);
                }
            }

        private:
            static constexpr neutrino::dim view_size{screen_w / 2, screen_h};

            // The whole world as one camera sees it, culled to what it shows.
            void draw_world(const neutrino::camera& cam) {
                WITH_STATE() {
                    neutrino::set_camera(cam);
                    const neutrino::world_bounds shown = neutrino::visible_world_bounds(cam);
                    const auto tile_of = [](float w) { return static_cast <int>(std::floor(w / 16.0f)); };
                    const int x0 = std::max(0, tile_of(shown.min.x));
                    const int y0 = std::max(0, tile_of(shown.min.y));
                    const int x1 = std::min(map_w - 1, tile_of(shown.max.x));
                    const int y1 = std::min(map_h - 1, tile_of(shown.max.y));
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, view_size.width, view_size.height},
                                             neutrino::color{40, 40, 60});
                    for (int ty = y0; ty <= y1; ++ty) {
                        for (int tx = x0; tx <= x1; ++tx) {
                            const neutrino::world_pos at{16.0f * static_cast <float>(tx),
                                                         16.0f * static_cast <float>(ty)};
                            neutrino::draw_picture(at, m_tiles.address(tile_at(tx, ty)));
                        }
                    }
                    const neutrino::quad_params centred{.pivot = neutrino::anchor::centre};
                    if (m_coin) {
                        neutrino::draw_picture(*m_coin, m_tiles.address(coin_tile), centred);
                    }
                    neutrino::draw_picture(m_one, m_tiles.address(ghost_tile), centred);
                    neutrino::draw_picture(m_two, m_tiles.address(creature_tile), centred);
                }
            }

            // A click at p: the world point under it, in whichever view it is on.
            void drop_coin(neutrino::render_pos p) {
                if (const std::optional <neutrino::world_pos> under = world_under(m_left_view, p, m_left)) {
                    m_coin = *under;
                }
                if (const std::optional <neutrino::world_pos> under = world_under(m_right_view, p, m_right)) {
                    m_coin = *under;
                }
            }

            // Each view a layer of its own size, put on its half of the screen.
            neutrino::layer_id m_left_view = declare_layer(
                {.size = view_size,
                 .style = {.destination = neutrino::to_render_rect(neutrino::rect{0, 0, screen_w / 2, screen_h})}});
            neutrino::layer_id m_right_view = declare_layer(
                {.size = view_size,
                 .style = {.destination = neutrino::to_render_rect(
                               neutrino::rect{screen_w / 2, 0, screen_w / 2, screen_h})}});
            neutrino::layer_id m_hud = declare_layer();
            neutrino::atlas m_tiles = load_tiles();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            neutrino::camera m_left{.zoom = 2.0f};
            neutrino::camera m_right{.zoom = 2.0f};
            neutrino::world_pos m_one{80.0f, 200.0f};
            neutrino::world_pos m_two{560.0f, 420.0f};
            std::optional <neutrino::world_pos> m_coin;    // where the last click dropped a coin
    };

    const tutorials::registration card{{
        .part = 67,
        .title = "Split the screen for two players",
        .summary = "Two views, two cameras: W A S D and the arrows",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <split_scene>(); }}};
}
