//
// Neutrino Tutorial 03: Moving with the Keyboard
//
// In this third step of the platformer tutorial, we introduce:
// 1. Reading user input from the per-frame `neutrino::input_snapshot`.
// 2. Continuous held state (`in.held(...)`) for horizontal running.
// 3. Discrete edge transitions (`in.pressed(...)`) for jump impulses.
// 4. Substep safety: why edges fire once per frame while held state persists.
// 5. Directing sprite visual facing with `neutrino::flip_mode::horizontal`.
// 6. Switching sprites and restarting one by assigning a new `sprite_instance`.
//

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/image_slicer.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/sprite/draw_sprite.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <neutrino/video/sprite/sprite_instance.hh>

#include <neutrino/entry_point.hh>
#include <neutrino/video/color.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace std::chrono_literals;

namespace {

    // Logical design resolution for our platformer.
    constexpr int logical_width = 640;
    constexpr int logical_height = 360;

    // Window dimensions at startup.
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // Ground position where character feet rest.
    constexpr int ground_y = 300;

    // Visual scale factor for pixel-art sprites.
    constexpr float sprite_scale = 2.0f;

    // Half-width of player sprite (16px authored frame * scale = 32px on screen).
    constexpr float player_half_width = 16.0f * sprite_scale;

    // Kinematic movement constants.
    constexpr float run_speed = 180.0f;    // Horizontal speed in pixels per second.
    constexpr float jump_velocity = -420.0f; // Initial upward impulse.
    constexpr float gravity = 980.0f;      // Downward acceleration.

    // Helper to resolve asset paths across build and run environments.
    [[nodiscard]] std::filesystem::path asset_path(const std::string& filename) {
#ifdef NEUTRINO_TUTORIAL_ASSET_DIR
        auto p = std::filesystem::path{NEUTRINO_TUTORIAL_ASSET_DIR} / filename;
        if (std::filesystem::exists(p)) {
            return p;
        }
#endif
        if (std::filesystem::exists("tutorials/assets/" + filename)) {
            return "tutorials/assets/" + filename;
        }
        if (std::filesystem::exists("assets/" + filename)) {
            return "assets/" + filename;
        }
        return filename;
    }

    // =========================================================================
    // The Pictures: load_player_sheet
    // =========================================================================
    // Four 32x32 cells of the sheet: the three of the walk, in its top row, and the jump, the
    // first of the second row. Each is held by its bottom centre, so the feet rest on y.
    constexpr std::size_t walk_0 = 0;
    constexpr std::size_t walk_1 = 1;
    constexpr std::size_t walk_2 = 2;
    constexpr std::size_t jumping = 3;

    [[nodiscard]] neutrino::atlas load_player_sheet() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::rect cells[] = {
            {0, 0, 32, 32}, {32, 0, 32, 32}, {64, 0, 32, 32}, // walk_0 .. walk_2
            {0, 32, 32, 32}                                   // jumping
        };
        return neutrino::atlas::create(
            neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre)),
            neutrino::atlas_texture_format::rgba);
    }

    // The walk: 0, 1, 2 and 1 again, 100 ms each, over and over.
    [[nodiscard]] neutrino::sprite make_walk(const neutrino::atlas& sheet) {
        neutrino::sprite_builder b;
        b.frame(sheet.address(walk_0), 100ms)
         .frame(sheet.address(walk_1), 100ms)
         .frame(sheet.address(walk_2), 100ms)
         .frame(sheet.address(walk_1), 100ms);
        return std::move(b).build();
    }

    // =========================================================================
    // The Scene: main_scene
    // =========================================================================
    class main_scene final : public neutrino::base_scene {
    public:
        main_scene() = default;

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // The sprite shown moves on by the tick.
            m_player.advance(dt);

            // 1. Exit cleanly on Escape press
            if (in.pressed(neutrino::key::escape)) {
                std::cout << "[Tutorial 03] Escape pressed - exiting\n";
                neutrino::pop_scene();
                return;
            }

            const float dt_sec = dt.count();

            // 2. Read continuous horizontal movement (Held State)
            // We check both Arrow keys and WASD keys.
            const bool move_left = in.held(neutrino::key::left) || in.held(neutrino::key::a);
            const bool move_right = in.held(neutrino::key::right) || in.held(neutrino::key::d);

            if (move_left != move_right) {
                const float dir = move_right ? 1.0f : -1.0f;
                m_player_x += dir * run_speed * dt_sec;
                m_facing_left = move_left;
            }

            // Clamp player within screen horizontal margins
            m_player_x = std::clamp(
                m_player_x, 
                player_half_width, 
                static_cast<float>(logical_width) - player_half_width
            );

            // 3. Read discrete jump impulse (Edge Transition)
            // in.pressed() returns true ONLY on the single frame the key was struck down.
            // If the key is held down continuously, in.pressed() returns false on subsequent ticks.
            const bool jump_pressed = in.pressed(neutrino::key::space) 
                                   || in.pressed(neutrino::key::up) 
                                   || in.pressed(neutrino::key::w);

            if (jump_pressed && m_on_ground) {
                m_player_vy = jump_velocity;
                m_on_ground = false;
                // Assigning a new instance starts a sprite from its beginning.
                m_player = neutrino::sprite_instance{m_jump};
            }

            // 4. Apply vertical integration and gravity when airborne
            if (!m_on_ground) {
                m_player_vy += gravity * dt_sec;
                m_player_y += m_player_vy * dt_sec;

                // Simple ground collision check (Step 4 introduces the real physics engine)
                if (m_player_y >= ground_y) {
                    m_player_y = ground_y;
                    m_player_vy = 0.0f;
                    m_on_ground = true;
                }
            }

            // 5. Choose the sprite from the state. A new instance starts its sprite from the
            // first frame, so it is assigned only when the sprite changes.
            if (m_on_ground) {
                const neutrino::sprite_id wanted = move_left != move_right ? m_walk : m_idle;
                if (m_player.sprite() != wanted) {
                    m_player = neutrino::sprite_instance{wanted};
                }
            }
        }

        void render() override {
            // 1. Draw sky background
            neutrino::draw_rect_fill(
                neutrino::rect{0, 0, logical_width, logical_height},
                neutrino::color{90, 160, 230, 255}
            );

            // 2. Draw ground strip
            constexpr int ground_height = logical_height - ground_y;
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y, logical_width, 10},
                neutrino::color{80, 185, 95, 255}
            );
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y + 10, logical_width, ground_height - 10},
                neutrino::color{110, 75, 45, 255}
            );

            // 3. Draw keybind instruction banner
            draw_instructions();

            // 4. Draw player sprite with horizontal flipping
            const auto flip = m_facing_left
                ? neutrino::flip_mode::horizontal
                : neutrino::flip_mode::none;

            neutrino::draw_sprite(
                neutrino::render_pos{m_player_x, m_player_y},
                m_player,
                {.scale = sprite_scale, .flip = flip}
            );
        }

    private:
        void draw_instructions() const {
            // Top HUD frame showing active movement controls
            neutrino::draw_rect_fill(neutrino::rect{12, 12, 380, 24}, neutrino::color{0, 0, 0, 160});
            neutrino::draw_rect(neutrino::rect{12, 12, 380, 24}, neutrino::colors::white);

            // Small indicator lamps for active input
            neutrino::draw_rect_fill(
                neutrino::rect{20, 18, 12, 12}, 
                m_facing_left ? neutrino::colors::yellow : neutrino::colors::dark_gray
            );
            neutrino::draw_rect_fill(
                neutrino::rect{36, 18, 12, 12}, 
                !m_facing_left ? neutrino::colors::yellow : neutrino::colors::dark_gray
            );
            neutrino::draw_rect_fill(
                neutrino::rect{56, 18, 12, 12}, 
                !m_on_ground ? neutrino::colors::cyan : neutrino::colors::dark_gray
            );
        }

        // The pictures, the sprites over them, and the one playing: declared in that order, so
        // they are made in it and go in the reverse.
        neutrino::atlas m_sheet = load_player_sheet();
        neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(walk_0));
        neutrino::sprite m_walk = make_walk(m_sheet);
        neutrino::sprite m_jump = neutrino::sprite::create(m_sheet.address(jumping), 1, 1000ms,
                                                           neutrino::sprite_loop::once);
        neutrino::sprite_instance m_player{m_idle};

        float m_player_x{120.0f};
        float m_player_y{ground_y};
        float m_player_vy{0.0f};

        bool m_facing_left{false};
        bool m_on_ground{true};
    };

    // =========================================================================
    // The Application: tutorial_app
    // =========================================================================
    class tutorial_app final : public neutrino::application {
    public:
        tutorial_app()
            : neutrino::application(make_config()) {
        }

    protected:
        std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
            return std::make_unique<main_scene>();
        }

    private:
        static neutrino::application_config make_config() {
            neutrino::application_config cfg;
            cfg.title = "Neutrino Tutorial 03 - Moving with the Keyboard";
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
