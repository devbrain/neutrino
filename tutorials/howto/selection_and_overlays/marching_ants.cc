//
// Neutrino How-to Recipe 43: March ants round a selection
//
// A paint program's selection over the map: black dashes on a white rectangle, crawling
// clockwise round it at 20 pixels a second. The dashes move because the line style's offset
// changes with the scene's clock; the period fits the perimeter a whole number of times, so the
// dashes meet where the line closes.
//
// Controls: Escape goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>

#include <map.hh>
#include <tutorials.hh>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {
    // Black dashes marching clockwise round r over a white line; `along` moves them.
    void draw_marching_ants(neutrino::rect r, int along) {
        const int perimeter = 2 * (r.w - 1) + 2 * (r.h - 1);
        // A period that fits the perimeter a whole number of times, so the dashes meet where the
        // line closes.
        const float length = static_cast <float>(perimeter);
        const float period = length / std::max(1.0f, std::round(length / 8.0f));
        neutrino::draw_rect(r, neutrino::colors::white);
        WITH_STATE() {
            neutrino::set_draw_color(neutrino::colors::black);
            // A larger offset moves the dashes back toward the start: -along moves them on.
            const float offset = -static_cast <float>(along);
            neutrino::set_line_style(neutrino::line_style::dashed(period / 2.0f, period / 2.0f, offset));
            neutrino::draw_rect(r, neutrino::line_params{});
        }
    }

    class marching_ants_scene : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
            }

            void render() override {
                draw_map(m_map, m_terrain, m_cam);
                draw_marching_ants(neutrino::rect{150, 90, 260, 150}, static_cast <int>(m_time * 20.0f));
            }

        private:
            tile_map m_map = make_map(96, 64);
            neutrino::atlas m_terrain =
                neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                        neutrino::texture_filter::nearest, terrain_pictures);
            neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 1.0f};
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 43,
        .title = "March ants round a selection",
        .summary = "Dashes that crawl round a rectangle",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return std::make_unique <marching_ants_scene>();
        }}};
}
