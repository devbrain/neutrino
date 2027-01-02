//
// How-to > HUD and text, recipe 15: Keep a name plate over a moving thing
//
// Three walkers on grass, seen through a camera three times zoomed, each with its name on a
// plate over its head. A plate follows its walker, and is kept inside the screen: when the
// walker leaves the screen, its plate stays at the edge with an arrow pointing the way. A timer
// stands in for the game: the camera follows Sir Pumpkin, and Gloop and Berry walk off to the
// sides and back, crossing over.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include <tutorials.hh>

#include "creatures.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace {
    using namespace hud_and_text;

    struct walker {
        std::string name;
        neutrino::world_pos feet;
        std::size_t picture;
    };

    class name_plate_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                // The demo: the camera follows the middle walker; the others wander off and back.
                m_time += dt.count();
                const float wander = 150.0f * std::sin(m_time * 0.5f);
                m_walkers[0].feet.x = 120.0f - wander;
                m_walkers[1].feet.x = 160.0f + 20.0f * std::sin(m_time * 1.3f);
                m_walkers[2].feet.x = 200.0f + wander;
                m_cam.target = neutrino::world_pos{m_walkers[1].feet.x, 175.0f};
            }

            void render() override {
                WITH_LAYER(m_world) {
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, screen_w, screen_h}, neutrino::color{60, 60, 96});
                    neutrino::set_camera(m_cam);
                    draw_ground(m_cam);
                    for (const walker& w : m_walkers) {
                        neutrino::draw_picture(w.feet, m_sheet.address(w.picture));
                    }
                }
                WITH_LAYER(m_hud) {
                    for (const walker& w : m_walkers) {
                        draw_name_plate(neutrino::world_pos{w.feet.x, w.feet.y - 18.0f}, w.name);
                    }
                }
            }

        private:
            // The name centred above `head`, kept `margin` inside the screen; pinned to a
            // side, an arrow points to where the walker is.
            void draw_name_plate(neutrino::world_pos head, std::string_view name) {
                constexpr int margin = 14;   // room for the arrow
                const neutrino::dim screen = neutrino::render_size();
                const neutrino::dim text = neutrino::measure(name, m_font);
                const int w = text.width + 12;
                const int h = text.height + 6;
                const neutrino::render_pos p = neutrino::to_render_coords(head, m_cam);
                const int want_x = static_cast <int>(std::lround(p.x)) - w / 2;
                const int want_y = static_cast <int>(std::lround(p.y)) - h;
                const int x = std::clamp(want_x, margin, screen.width - margin - w);
                const int y = std::clamp(want_y, margin, screen.height - margin - h);

                neutrino::draw_rect_fill(neutrino::rect{x, y, w, h}, neutrino::color{0, 0, 0, 170});
                neutrino::draw_text(neutrino::point{x + 6, y + 3}, name, m_font);
                if (x != want_x) {
                    const float side = x > want_x ? static_cast <float>(x) - 2.0f : static_cast <float>(x + w) + 2.0f;
                    const float dir = x > want_x ? -1.0f : 1.0f;
                    const float mid = static_cast <float>(y) + static_cast <float>(h) / 2.0f;
                    const std::array <neutrino::render_pos, 3> arrow{{{side, mid - 7.0f},
                                                                      {side + 8.0f * dir, mid},
                                                                      {side, mid + 7.0f}}};
                    neutrino::fill_polygon(arrow, neutrino::color{255, 220, 60});
                }
            }

            neutrino::layer_id m_world = declare_layer();
            neutrino::layer_id m_hud = declare_layer();
            neutrino::atlas m_sheet = load_creatures();
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            neutrino::camera m_cam{.target = neutrino::world_pos{160.0f, 175.0f}, .zoom = 3.0f};
            std::array <walker, 3> m_walkers{{{"Gloop", {120.0f, ground_y}, 0},
                                              {"Sir Pumpkin", {160.0f, ground_y}, 1},
                                              {"Berry", {200.0f, ground_y}, 2}}};
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 15,
        .title = "A name plate over a walker",
        .summary = "A label that follows a walker and stays on screen",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <name_plate_scene>();
        }}};
}
