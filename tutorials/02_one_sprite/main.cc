//
// Neutrino Tutorial 02: One Sprite on Screen
//
// In this second step of the platformer tutorial, we introduce:
// 1. Loading a sprite sheet from disk with `load_image`.
// 2. Cutting it into pictures with `slice_grid`, each held by its bottom centre, so a
//    character drawn at (x, ground_y) stands on the ground.
// 3. Uploading the pictures as an `atlas`.
// 4. Describing sprites: which pictures, and for how long each (`sprite`).
// 5. Playing one with a `sprite_instance`, advanced in `fixed_update`.
// 6. Drawing it with `neutrino::draw_sprite`.
// 7. Declaring the atlas, the sprites and the instance in that order.
//

#include <neutrino/application.hh>
#include <neutrino/input/keys.hh>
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

#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

using namespace std::chrono_literals;

namespace {

    // Logical design resolution for our platformer.
    // Operating in 640x360 coordinates decoupled from physical monitor resolution.
    constexpr int logical_width = 640;
    constexpr int logical_height = 360;

    // Window dimensions at startup.
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    // Visual scale factor for pixel-art sprites.
    constexpr float sprite_scale = 2.0f;

    // Helper function to resolve asset paths across build and run environments.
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
    // The sheet is a grid of 32x32 cells. The player's first three cells, in its top row, are
    // all we need. Each picture is held by its bottom centre (pixel {16, 32}): drawing it at
    // (x, ground_y) rests the character's feet on the ground.
    [[nodiscard]] neutrino::atlas load_player_sheet() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::image_bank pictures =
            neutrino::slice_grid(sheet, {.cell = {32, 32}, .count = 3}, neutrino::anchor::bottom_centre);
        // build_atlas packs the pictures onto a page on the CPU; atlas::create uploads it.
        return neutrino::atlas::create(neutrino::build_atlas(pictures), neutrino::atlas_texture_format::rgba);
    }

    // The walk: pictures 0, 1, 2 and 1 again, 100 ms each, over and over.
    [[nodiscard]] neutrino::sprite make_walk(const neutrino::atlas& sheet) {
        neutrino::sprite_builder b;
        b.frame(sheet.address(0), 100ms)
         .frame(sheet.address(1), 100ms)
         .frame(sheet.address(2), 100ms)
         .frame(sheet.address(1), 100ms)
         .loop(neutrino::sprite_loop::loop);
        return std::move(b).build();
    }

    // =========================================================================
    // The Scene: main_scene
    // =========================================================================
    class main_scene final : public neutrino::base_scene {
    public:
        main_scene() = default;

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            // The game plays its sprites: each instance moves on by the tick. A sprite never
            // advanced stays on its frame, and a paused scene gets no fixed_update, so its
            // sprites stand still.
            m_player.advance(dt);

            // Press Escape to pop the scene and cleanly exit.
            if (in.pressed(neutrino::key::escape)) {
                std::cout << "[Tutorial 02] Escape pressed - exiting\n";
                neutrino::pop_scene();
            }
        }

        void render() override {
            // 1. Draw sky background.
            neutrino::draw_rect_fill(
                neutrino::rect{0, 0, logical_width, logical_height},
                neutrino::color{90, 160, 230, 255}
            );

            // 2. Draw ground strip.
            constexpr int ground_y = 300;
            constexpr int ground_height = logical_height - ground_y;

            // Green grass layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y, logical_width, 10},
                neutrino::color{80, 185, 95, 255}
            );
            // Brown soil layer
            neutrino::draw_rect_fill(
                neutrino::rect{0, ground_y + 10, logical_width, ground_height - 10},
                neutrino::color{110, 75, 45, 255}
            );

            // 3. Draw the player sprite standing on the ground!
            // Because its pictures are held by their bottom centre, passing y = ground_y puts the
            // character's feet directly on top of the grass. The scale works about that point.
            neutrino::draw_sprite(
                neutrino::render_pos{m_player_x, ground_y},
                m_player,
                {.scale = sprite_scale}
            );
        }

    private:
        // Members are made in the order they are declared, and go in the reverse order:
        // 1. m_sheet owns the uploaded pictures;
        // 2. m_idle and m_walk describe sprites over them (a still, and the walk);
        // 3. m_player plays one of them. It owns nothing: a copyable value.
        // The scene is made once the application is ready, so the atlas can be uploaded here.
        neutrino::atlas m_sheet = load_player_sheet();
        neutrino::sprite m_idle = neutrino::sprite::create(m_sheet.address(0));
        neutrino::sprite m_walk = make_walk(m_sheet);
        neutrino::sprite_instance m_player{m_idle};

        // Player position in logical render coordinates.
        float m_player_x{120.0f};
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
            cfg.title = "Neutrino Tutorial 02 - One Sprite on Screen";
            cfg.width = window_width;
            cfg.height = window_height;
            cfg.flags = neutrino::window_flags::resizable;

            // Fixed 640x360 virtual design resolution, letterboxed to the window.
            cfg.logical_size = neutrino::dim{logical_width, logical_height};
            cfg.scale = neutrino::scale_mode::letterbox;

            return cfg;
        }
    };

} // namespace

// SDL entry point macro linking the application to SDL's main loop.
NEUTRINO_MAIN(tutorial_app)
