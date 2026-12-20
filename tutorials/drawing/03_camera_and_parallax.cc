//
// Neutrino Drawing Tutorial 03: Camera & Parallax
//
// Demonstrates:
// 1. A look-at camera, `neutrino::camera`, made painter state with set_camera(): every draw at a
//    world_pos goes through it, scaled by its zoom; draws at a point do not, so the HUD shares
//    the layer with the world.
// 2. Smooth tracking with exponential damping, and a zoom (Q and E) kept finite and positive.
// 3. Parallax planes, each a camera of its own made with with_parallax(): across, the far
//    clouds move a quarter as fast as the world and the hills a little over half as fast; up and
//    down, they move with it, so the hills stay on the ground. Every plane lines up where the
//    camera's target is its parallax_rest.
// 4. visible_world_bounds(): the world area a camera shows, used to draw just the tiles of an
//    endless backdrop and ground that are on screen.
//

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/image_slicer.hh>
#include <neutrino/video/painter/camera.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>

#include <neutrino/entry_point.hh>
#include <neutrino/video/color.hh>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {

    constexpr int logical_width = 640;
    constexpr int logical_height = 360;
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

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
    // The Pictures
    // =========================================================================
    // Two atlases from one sheet. What stands in the world is held by its bottom centre, where
    // it stands; the scenery by its top-left corner, so tiles laid side by side meet.
    constexpr std::size_t player_picture = 0;
    constexpr std::size_t tree_picture = 1;
    constexpr std::size_t coin_picture = 2;

    constexpr std::size_t clouds_picture = 0;  // the backdrop's sky and clouds
    constexpr std::size_t hills_picture = 1;   // the backdrop's hills, below its clouds
    constexpr std::size_t grass_picture = 2;   // a ground tile, grass on top
    constexpr std::size_t dirt_picture = 3;    // a ground tile, all dirt

    // The scenery is drawn twice its size in the sheet.
    constexpr float scenery_scale = 2.0f;
    constexpr float backdrop_width = 160.0f * scenery_scale;  // both bands are 160 pixels wide
    constexpr float clouds_height = 78.0f * scenery_scale;
    constexpr float hills_height = 42.0f * scenery_scale;
    constexpr float tile_size = 16.0f * scenery_scale;

    struct pictures {
        neutrino::atlas standing;
        neutrino::atlas scenery;
    };

    [[nodiscard]] pictures load_pictures() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::rect standing[] = {
            {0, 0, 32, 32},     // player_picture
            {208, 0, 48, 48},   // tree_picture
            {80, 112, 16, 16},  // coin_picture
        };
        // The backdrop, at the bottom left of the sheet, cut into two bands that meet: each
        // plane moves at its own speed. The ground tiles repeat every 16 pixels, so they tile.
        const neutrino::rect scenery[] = {
            {0, 184, 160, 78},  // clouds_picture
            {0, 262, 160, 42},  // hills_picture
            {216, 48, 16, 16},  // grass_picture
            {216, 80, 16, 16},  // dirt_picture
        };
        // Nearest filtering keeps the pixel art sharp at any zoom, and the tiles' edges clean.
        return pictures{
            neutrino::atlas::create(neutrino::build_atlas(neutrino::slice_image(sheet, standing,
                                                                                neutrino::anchor::bottom_centre)),
                                    neutrino::atlas_texture_format::rgba, neutrino::texture_filter::nearest),
            neutrino::atlas::create(neutrino::build_atlas(neutrino::slice_image(sheet, scenery)),
                                    neutrino::atlas_texture_format::rgba, neutrino::texture_filter::nearest),
        };
    }

    // The sky behind every plane: the backdrop's own colour above its clouds.
    constexpr neutrino::color sky{69, 186, 230, 255};

    // Where the ground's grass begins, and where the player starts.
    constexpr float ground_y = 260.0f;
    constexpr neutrino::world_pos start{320.0f, ground_y};

    // =========================================================================
    // The Scene
    // =========================================================================
    class camera_parallax_scene final : public neutrino::base_scene {
    public:
        camera_parallax_scene() {
            // Trees across a wide world, and coins floating above it.
            for (int x = -600; x <= 1800; x += 120) {
                m_trees.push_back(neutrino::world_pos{static_cast<float>(x), ground_y});
            }
            for (int x = -500; x <= 1700; x += 180) {
                m_coins.push_back(neutrino::world_pos{static_cast<float>(x), 190.0f});
            }
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }

            const float dt_sec = dt.count();
            constexpr float move_speed = 220.0f;

            // 1. The player moves with the arrows or WASD.
            neutrino::world_delta step{};
            if (in.held(neutrino::key::right) || in.held(neutrino::key::d)) step.x += move_speed * dt_sec;
            if (in.held(neutrino::key::left)  || in.held(neutrino::key::a)) step.x -= move_speed * dt_sec;
            if (in.held(neutrino::key::down)  || in.held(neutrino::key::s)) step.y += move_speed * dt_sec;
            if (in.held(neutrino::key::up)    || in.held(neutrino::key::w)) step.y -= move_speed * dt_sec;
            m_player += step;

            // 2. Q zooms out, E zooms in: the zoom stays finite and positive.
            if (in.held(neutrino::key::q)) m_cam.zoom = std::max(0.5f, m_cam.zoom - 0.7f * dt_sec);
            if (in.held(neutrino::key::e)) m_cam.zoom = std::min(2.5f, m_cam.zoom + 0.7f * dt_sec);

            // 3. The camera follows the player smoothly, with exponential damping.
            const float blend = 1.0f - std::exp(-6.0f * dt_sec);
            m_cam.target += (m_player - m_cam.target) * blend;
        }

        void render() override {
            // The sky: a screen-space fill, under everything.
            neutrino::draw_rect_fill(neutrino::rect{0, 0, logical_width, logical_height}, sky);

            // 4. The planes, back to front, each through a camera of its own: a factor per axis,
            //    slower across, as fast up and down. WITH_STATE gives the scene's camera back at
            //    the end of each block.
            WITH_STATE() {
                draw_band(m_cam.with_parallax(0.25f, 1.0f), clouds_picture, ground_y + 20.0f - hills_height - clouds_height);
            }
            WITH_STATE() {
                draw_band(m_cam.with_parallax(0.55f, 1.0f), hills_picture, ground_y + 20.0f - hills_height);
            }

            // 5. The world itself, at parallax 1: the scene's camera.
            neutrino::set_camera(m_cam);
            draw_ground();
            // Call order: the trees, then the coins, then the player in front.
            for (const neutrino::world_pos& tree : m_trees) {
                neutrino::draw_picture(tree, m_pictures.standing.address(tree_picture), {.scale = 1.5f});
            }
            for (const neutrino::world_pos& coin : m_coins) {
                neutrino::draw_picture(coin, m_pictures.standing.address(coin_picture), {.scale = 1.8f});
            }
            neutrino::draw_picture(m_player, m_pictures.standing.address(player_picture), {.scale = 2.0f});

            // 6. The HUD, at points: the camera does not move it.
            render_hud();
        }

    private:
        // One band of the backdrop, its top at @p top, repeated across what @p plane shows.
        void draw_band(const neutrino::camera& plane, std::size_t picture, float top) {
            neutrino::set_camera(plane);
            const neutrino::world_bounds shown = neutrino::visible_world_bounds(plane);
            for (float x = std::floor(shown.min.x / backdrop_width) * backdrop_width; x < shown.max.x; x += backdrop_width) {
                neutrino::draw_picture(neutrino::world_pos{x, top}, m_pictures.scenery.address(picture),
                                       {.scale = scenery_scale});
            }
        }

        // A row of grass tiles at the ground line, and dirt below it down to the bottom of the
        // screen: only the tiles the camera shows.
        void draw_ground() {
            const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
            const float first_x = std::floor(shown.min.x / tile_size) * tile_size;
            for (float y = ground_y; y < shown.max.y; y += tile_size) {
                if (y + tile_size <= shown.min.y) {
                    continue;
                }
                const std::size_t tile = y == ground_y ? grass_picture : dirt_picture;
                for (float x = first_x; x < shown.max.x; x += tile_size) {
                    neutrino::draw_picture(neutrino::world_pos{x, y}, m_pictures.scenery.address(tile),
                                           {.scale = scenery_scale});
                }
            }
        }

        void render_hud() {
            // A panel showing the zoom.
            neutrino::draw_rect_fill(neutrino::rect{12, 12, 340, 24}, neutrino::color{0, 0, 0, 180});
            neutrino::draw_rect(neutrino::rect{12, 12, 340, 24}, neutrino::colors::white);

            const int zoom_bar_w = static_cast<int>((m_cam.zoom / 2.5f) * 60.0f);
            neutrino::draw_rect_fill(neutrino::rect{20, 18, zoom_bar_w, 12}, neutrino::colors::cyan);
            neutrino::draw_rect(neutrino::rect{20, 18, 60, 12}, neutrino::colors::light_gray);
        }

        pictures m_pictures = load_pictures();
        // At the start the camera looks at the player, and that view is where the planes line
        // up: their positions above are the world's as seen from there.
        neutrino::camera m_cam{.target = start, .zoom = 1.0f, .parallax_rest = start};
        neutrino::world_pos m_player = start;

        std::vector<neutrino::world_pos> m_trees;
        std::vector<neutrino::world_pos> m_coins;
    };

    class tutorial_app final : public neutrino::application {
    public:
        tutorial_app()
            : neutrino::application(make_config()) {
        }

    protected:
        std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
            return std::make_unique<camera_parallax_scene>();
        }

    private:
        static neutrino::application_config make_config() {
            neutrino::application_config cfg;
            cfg.title = "Neutrino Drawing Tutorial 03 - Camera & Parallax";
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
