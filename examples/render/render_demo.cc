//
// Created by igor on 26/11/2026.
//

#include <neutrino/application.hh>
#include <neutrino/neutrino.hh>
#include <neutrino/entry_point.hh>

#include "rotozoom_bmp.hh"
#include "neutrino/simplex/entry_point.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

constexpr auto window_width = 640;
constexpr auto window_height = 480;

namespace {
    // The night outside the torch's reach, and the torch's warm light.
    constexpr neutrino::color ambient{30, 30, 55, 255};
    constexpr neutrino::color torch_colour{255, 190, 110, 255};
    constexpr int glow_size = 256;

    // A soft round light: white in the middle, fading to black at the rim. Drawn with the add
    // blend, black adds nothing, so only the glow shows.
    neutrino::image make_glow() {
        auto b = neutrino::rgba_image_builder(neutrino::dim{glow_size, glow_size});
        constexpr float radius = glow_size / 2.0f;
        for (int y = 0; y < glow_size; ++y) {
            for (int x = 0; x < glow_size; ++x) {
                const float dx = (static_cast <float>(x) + 0.5f - radius) / radius;
                const float dy = (static_cast <float>(y) + 0.5f - radius) / radius;
                const float v = std::clamp(1.0f - std::sqrt(dx * dx + dy * dy), 0.0f, 1.0f);
                const auto c = static_cast <std::uint8_t>(255.0f * v * v);
                b.set(x, y, neutrino::color{c, c, c, 255});
            }
        }
        return std::move(b).build();
    }

    // @p img as the only picture of a new registered atlas.
    neutrino::atlas_address upload(const neutrino::image& img) {
        neutrino::image_atlas atlas = neutrino::build_atlas(img);
        const neutrino::atlas_address address = atlas.address(0);
        neutrino::register_atlas(std::move(atlas));
        return address;
    }

    class main_scene : public neutrino::base_scene {
        public:
            explicit main_scene()
                : m_img(neutrino::load_picture(assets::rotozoom_bmp)),
                  m_glow(upload(make_glow())),
                  // A mod layer multiplies what is below by its colour. It starts each frame
                  // white (no change); render() paints the night into it and the torch adds
                  // light back.
                  m_light(declare_layer({.style = {.blend = neutrino::blend_mode::mod}})) {
            }

            void fixed_update(neutrino::sim_duration dt,
                              [[maybe_unused]] const neutrino::input_snapshot& in) override {
                m_alpha = m_alpha + 5.0f * dt.count(); // 5 degrees per second
                m_time += dt.count();
                if (in.pointer().on_screen) {
                    m_torch = in.pointer().render; // the torch follows the mouse
                }
            }

            void render() override {
                // Held by its centre at the window's centre, it turns about its own centre.
                neutrino::draw_picture(neutrino::point{window_width / 2, window_height / 2}, m_img,
                                       {.pivot = neutrino::anchor::centre, .rotation_degrees = m_alpha});

                // The light map, multiplied over everything drawn above.
                WITH_LAYER(m_light) {
                    neutrino::draw_rect_fill(neutrino::rect{0, 0, window_width, window_height}, ambient);
                    WITH_STATE() {
                        neutrino::set_draw_blend_mode(neutrino::blend_mode::add);
                        // A flame does not hold still: two waves out of step make it flicker.
                        const float flicker = 1.0f + 0.04f * std::sin(m_time * 11.0f)
                                              + 0.03f * std::sin(m_time * 27.0f);
                        neutrino::draw_picture(m_torch, m_glow,
                                               {.pivot = neutrino::anchor::centre, .scale = 1.6f * flicker,
                                                .tint = torch_colour});
                    }
                }
            }

        private:
            neutrino::atlas_address m_img;
            neutrino::atlas_address m_glow;
            neutrino::layer_id m_light;
            neutrino::render_pos m_torch{window_width / 2.0f, window_height / 2.0f};
            float m_alpha{0.0f};
            float m_time{0.0f};
    };

    class render_demo_app final : public neutrino::application {
        neutrino::global_action quit_action{
            "Quit",
            {neutrino::key::escape},
            [this] { quit(); }
        };

        public:
            render_demo_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <main_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Render Demo";
                cfg.width = window_width;
                cfg.height = window_height;
                cfg.flags = neutrino::window_flags::resizable;
                cfg.logical_size = neutrino::dim{window_width, window_height};
                cfg.scale = neutrino::scale_mode::integer_scale;
                return cfg;
            }

        protected:
            void ready() override {
            }
    };
}

NEUTRINO_MAIN(render_demo_app)
