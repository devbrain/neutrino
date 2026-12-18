//
// Created by igor on 05/07/2026.
//

#include <neutrino/neutrino.hh>
#include <neutrino/application.hh>
#include <failsafe/enforce.hh>
#include <neutrino/entry_point.hh>
#include <neutrino/video/image/image_loader.hh>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <utility>

using namespace std::chrono_literals;

namespace {
    constexpr int window_width = 640;
    constexpr int window_height = 360;
    constexpr int ground_y = 268;
    constexpr float player_scale = 3.0f;
    constexpr float prop_scale = 3.0f;
    constexpr float player_half_width = 16.0f * player_scale;

    // The pictures cut from the sheet, by number: each is held by its bottom centre, so it
    // stands on the point it is drawn at.
    enum picture : std::size_t {
        player_idle, player_walk_0, player_walk_1, player_walk_2, player_jump,
        spark_0, spark_1, spark_2, coin_0, coin_1
    };

    constexpr neutrino::rect demo_cells[] = {
        {0, 0, 32, 32},     // player_idle
        {0, 0, 32, 32},     // player_walk_0
        {32, 0, 32, 32},    // player_walk_1
        {64, 0, 32, 32},    // player_walk_2
        {0, 32, 32, 32},    // player_jump
        {192, 0, 16, 16},   // spark_0
        {192, 16, 16, 16},  // spark_1
        {192, 32, 16, 16},  // spark_2
        {80, 112, 16, 16},  // coin_0
        {96, 112, 16, 16}   // coin_1
    };

    [[nodiscard]] std::filesystem::path demo_asset_path() {
        return std::filesystem::path{NEUTRINO_SPRITE_DEMO_ASSET_DIR} / "arcade_platformerV2.png";
    }

    [[nodiscard]] neutrino::image load_demo_sheet() {
        const auto loaded = neutrino::load_image(demo_asset_path()); // throws if the file can't be decoded

        auto converted = loaded.convert(neutrino::pixel_format::RGBA8888);
        ENFORCE(converted.has_value());

        auto matte = converted->get_pixel(0, 0);
        ENFORCE(matte.has_value());

        for (int y = 0; y < converted->height(); ++y) {
            for (int x = 0; x < converted->width(); ++x) {
                auto pixel = converted->get_pixel(x, y);
                ENFORCE(pixel.has_value());

                if (pixel->r == matte->r && pixel->g == matte->g && pixel->b == matte->b) {
                    pixel->a = 0;
                    auto written = converted->put_pixel(x, y, *pixel);
                    ENFORCE(written.has_value());
                }
            }
        }

        return std::move(*converted);
    }

    // The matted sheet cut into its pictures, packed and uploaded.
    [[nodiscard]] neutrino::atlas make_demo_atlas() {
        return neutrino::atlas::create(
            neutrino::build_atlas(neutrino::slice_image(load_demo_sheet(), demo_cells, neutrino::anchor::bottom_centre)),
            neutrino::atlas_texture_format::rgba);
    }

    // A sprite of @p pictures, @p each shown for @p each.
    [[nodiscard]] neutrino::sprite make_sprite(const neutrino::atlas& sheet, std::initializer_list <picture> pictures,
                                               std::chrono::milliseconds each, neutrino::sprite_loop loop) {
        neutrino::sprite_builder b;
        for (const picture p : pictures) {
            b.frame(sheet.address(p), each);
        }
        b.loop(loop);
        return std::move(b).build();
    }

    enum class player_mode {
        idle,
        walk,
        jump
    };

    class sprite_demo_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                m_player.advance(dt);
                m_torch.advance(dt);
                m_coin.advance(dt);

                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }

                const float seconds = dt.count();
                const bool left = in.held(neutrino::key::left)
                    || in.held(neutrino::key::a);
                const bool right = in.held(neutrino::key::right)
                    || in.held(neutrino::key::d);
                const bool jump_pressed = in.pressed(neutrino::key::space)
                    || in.pressed(neutrino::key::up);

                if (left != right) {
                    m_player_x += (right ? 1.0f : -1.0f) * 90.0f * seconds;
                    m_player_x = std::clamp(m_player_x, player_half_width, static_cast <float>(window_width) - player_half_width);
                    m_facing_left = left;
                }

                if (jump_pressed && m_on_ground) {
                    m_on_ground = false;
                    m_player_vy = -210.0f;
                    m_mode = player_mode::jump;
                    m_player = neutrino::sprite_instance{m_jump};
                }

                if (!m_on_ground) {
                    m_player_vy += 520.0f * seconds;
                    m_player_y += m_player_vy * seconds;
                    if (m_player_y >= ground_y) {
                        m_player_y = ground_y;
                        m_player_vy = 0.0f;
                        m_on_ground = true;
                    }
                }

                if (m_on_ground) {
                    // A new instance starts its sprite from the first frame: assigned only when
                    // the mode changes.
                    if (left != right) {
                        if (m_mode != player_mode::walk) {
                            m_mode = player_mode::walk;
                            m_player = neutrino::sprite_instance{m_walk};
                        }
                    } else if (m_mode != player_mode::idle) {
                        m_mode = player_mode::idle;
                        m_player = neutrino::sprite_instance{m_idle};
                    }
                }
            }

            void render() override {
                draw_background();

                neutrino::draw_sprite(neutrino::point{430, ground_y - 4}, m_torch, {.scale = prop_scale});
                neutrino::draw_sprite(neutrino::point{470, ground_y - 4}, m_coin, {.scale = prop_scale});

                const auto player_flip = m_facing_left ? neutrino::flip_mode::horizontal : neutrino::flip_mode::none;
                neutrino::draw_sprite(
                    neutrino::render_pos{m_player_x, m_player_y},
                    m_player,
                    {.scale = player_scale, .flip = player_flip});
            }

        private:
            static void draw_background() {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, window_width, window_height}, neutrino::color{118, 196, 255, 255});
                neutrino::draw_rect_fill(neutrino::rect{0, ground_y + 8, window_width, window_height - ground_y - 8}, neutrino::color{60, 150, 86, 255});
                neutrino::draw_rect_fill(neutrino::rect{0, ground_y - 4, window_width, 12}, neutrino::color{72, 190, 100, 255});
                neutrino::draw_rect_fill(neutrino::rect{390, ground_y - 20, 72, 24}, neutrino::color{116, 82, 46, 255});
                neutrino::draw_rect_fill(neutrino::rect{418, ground_y - 48, 16, 32}, neutrino::color{86, 55, 32, 255});
            }

            // Declared atlas -> sprites -> instances: made in that order, gone in the reverse.
            // The instances own nothing; the sprites must outlive them, the atlas the sprites.
            neutrino::atlas m_sheet = make_demo_atlas();
            neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(player_idle));
            neutrino::sprite m_walk = make_sprite(m_sheet, {player_walk_0, player_walk_1, player_walk_2, player_walk_1},
                                                  90ms, neutrino::sprite_loop::loop);
            neutrino::sprite m_jump = make_sprite(m_sheet, {player_jump, player_idle}, 140ms, neutrino::sprite_loop::once);
            neutrino::sprite m_torch_sprite = make_sprite(m_sheet, {spark_0, spark_1, spark_2, spark_1}, 120ms,
                                                          neutrino::sprite_loop::loop);
            neutrino::sprite m_coin_sprite = make_sprite(m_sheet, {coin_0, coin_1}, 160ms, neutrino::sprite_loop::loop);
            neutrino::sprite_instance m_player{m_idle};
            neutrino::sprite_instance m_torch{m_torch_sprite};
            neutrino::sprite_instance m_coin{m_coin_sprite};
            float m_player_x{120.0f};
            float m_player_y{static_cast <float>(ground_y)};
            float m_player_vy{0.0f};
            bool m_on_ground{true};
            bool m_facing_left{false};
            player_mode m_mode{player_mode::idle};
    };

    class sprite_demo_app final : public neutrino::application {
        public:
            sprite_demo_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <sprite_demo_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Sprite Demo";
                cfg.width = window_width;
                cfg.height = window_height;
                cfg.flags = neutrino::window_flags::resizable;
                // Fixed 640x360 design resolution, integer-scaled to the window: the
                // demo always draws in these coordinates and a larger window scales
                // it up crisply (pixel-art friendly) instead of showing more.
                cfg.logical_size = neutrino::dim{window_width, window_height};
                cfg.scale = neutrino::scale_mode::integer_scale;
                return cfg;
            }
    };
}

NEUTRINO_MAIN(sprite_demo_app)
