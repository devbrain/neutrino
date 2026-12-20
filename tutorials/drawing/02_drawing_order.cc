//
// Neutrino Drawing Tutorial 02: Drawing Order
//
// Demonstrates:
// 1. Declared layers for the planes of a scene: they stack in the order they are declared,
//    whatever order the code draws them in. The HUD here is drawn first and still lies on top.
// 2. Call order within a layer for the other categories: the floor, then the shadows, then
//    what stands on the floor, then a spark flying over it all.
// 3. The game's own sort for depth: trees and walkers in one list, sorted by where their feet
//    are with std::stable_sort, so a walker north of a tree goes behind it and one south of it
//    in front. Stable: things at the same y keep the order they were listed in.
// 4. The same scene in plain call order instead (Tab or Space): every walker drawn before every
//    tree, so the trees cover the walkers even when they stand in front.
//

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/image/image_loader.hh>
#include <neutrino/video/image/image_slicer.hh>
#include <neutrino/video/painter/layer_ops.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/painter/draw_picture.hh>

#include <neutrino/entry_point.hh>
#include <neutrino/video/color.hh>

#include <algorithm>
#include <array>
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
    // Three cells of the sheet, each held by its bottom centre: where it stands.
    constexpr std::size_t walker_picture = 0;
    constexpr std::size_t tree_picture = 1;
    constexpr std::size_t spark_picture = 2;

    [[nodiscard]] neutrino::atlas load_pictures() {
        const neutrino::image sheet = neutrino::load_image(asset_path("arcade_platformer.png"));
        const neutrino::rect cells[] = {
            {0, 0, 32, 32},     // walker_picture
            {208, 0, 48, 48},   // tree_picture
            {128, 112, 16, 16}, // spark_picture
        };
        return neutrino::atlas::create(
            neutrino::build_atlas(neutrino::slice_image(sheet, cells, neutrino::anchor::bottom_centre)),
            neutrino::atlas_texture_format::rgba);
    }

    // A walker paces up and down across the tree line, swaying a little.
    struct walker {
        neutrino::render_pos feet;
        float base_x = 0.0f;
        float base_y = 0.0f;
        float speed = 1.0f;
        float phase = 0.0f;
    };

    // One thing that stands on the floor: where its feet are, and how it is drawn.
    struct standing {
        neutrino::render_pos feet;
        std::size_t picture;
        float scale;
    };

    // =========================================================================
    // The Scene
    // =========================================================================
    class drawing_order_scene final : public neutrino::base_scene {
    public:
        // The layers are declared bottom to top: the world, then the HUD over it.
        drawing_order_scene()
            : m_world(declare_layer()),
              m_hud(declare_layer()) {
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::key::tab) || in.pressed(neutrino::key::space)) {
                m_sorted = !m_sorted;
            }

            m_elapsed += dt.count();
            for (walker& w : m_walkers) {
                w.feet.y = w.base_y + 45.0f * std::sin(m_elapsed * w.speed + w.phase);
                w.feet.x = w.base_x + 15.0f * std::cos(m_elapsed * 0.5f + w.phase);
            }
            m_spark = {340.0f + 160.0f * std::cos(m_elapsed * 2.0f), 180.0f + 70.0f * std::sin(m_elapsed * 2.0f)};
        }

        void render() override {
            // 1. The HUD first, in code: its layer is declared after the world's, so it is
            //    still drawn over the world when the layers are combined.
            WITH_LAYER(m_hud) {
                render_hud();
            }

            WITH_LAYER(m_world) {
                // 2. Call order: each category is drawn over the ones before it.
                render_floor();
                render_shadows();
                if (m_sorted) {
                    render_sorted();
                } else {
                    render_unsorted();
                }
                // The spark flies over everything, so it is drawn last.
                neutrino::draw_picture(m_spark, m_sheet.address(spark_picture),
                                       {.pivot = neutrino::anchor::centre, .scale = 2.5f});
            }
        }

    private:
        void render_floor() {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, logical_width, logical_height}, neutrino::color{40, 50, 60, 255});
            // Grid lines to show the floor's depth.
            for (int y = 80; y <= 300; y += 40) {
                neutrino::draw_line(neutrino::point{40, y}, neutrino::point{600, y}, neutrino::color{55, 68, 82, 255});
            }
            for (int x = 80; x <= 560; x += 60) {
                neutrino::draw_line(neutrino::point{x, 80}, neutrino::point{x, 300}, neutrino::color{50, 62, 75, 255});
            }
        }

        // A spark under each walker's feet stands for its shadow: drawn before anything that
        // stands, so always under it.
        void render_shadows() {
            for (const walker& w : m_walkers) {
                neutrino::draw_picture(w.feet, m_sheet.address(spark_picture),
                                       {.pivot = neutrino::anchor::centre, .scale = 1.8f});
            }
        }

        // 3. The game's own sort: everything that stands, in one list, drawn from the back (the
        //    smallest y) to the front.
        void render_sorted() {
            std::vector <standing> list;
            for (const neutrino::render_pos& t : m_trees) {
                list.push_back({t, tree_picture, 1.5f});
            }
            for (const walker& w : m_walkers) {
                list.push_back({w.feet, walker_picture, 2.0f});
            }
            std::stable_sort(list.begin(), list.end(),
                             [](const standing& a, const standing& b) { return a.feet.y < b.feet.y; });
            for (const standing& s : list) {
                neutrino::draw_picture(s.feet, m_sheet.address(s.picture), {.scale = s.scale});
            }
        }

        // 4. Plain call order: the walkers, then the trees, whatever their y.
        void render_unsorted() {
            for (const walker& w : m_walkers) {
                neutrino::draw_picture(w.feet, m_sheet.address(walker_picture), {.scale = 2.0f});
            }
            for (const neutrino::render_pos& t : m_trees) {
                neutrino::draw_picture(t, m_sheet.address(tree_picture), {.scale = 1.5f});
            }
        }

        void render_hud() {
            // The banner says which order is shown: green sorted, red plain call order.
            const neutrino::color banner = m_sorted ? neutrino::color{39, 174, 96, 220}
                                                    : neutrino::color{192, 57, 43, 220};
            neutrino::draw_rect_fill(neutrino::rect{16, 16, 360, 28}, banner);
            neutrino::draw_rect(neutrino::rect{16, 16, 360, 28}, neutrino::colors::white);

            neutrino::draw_rect_fill(neutrino::rect{16, 320, 420, 24}, neutrino::color{0, 0, 0, 180});
            neutrino::draw_rect(neutrino::rect{16, 320, 420, 24}, neutrino::colors::light_gray);
        }

        neutrino::layer_id m_world;
        neutrino::layer_id m_hud;
        neutrino::atlas m_sheet = load_pictures();

        // Three trees on one line, and three walkers crossing it.
        std::array <neutrino::render_pos, 3> m_trees{{{200.0f, 180.0f}, {340.0f, 180.0f}, {480.0f, 180.0f}}};
        std::array <walker, 3> m_walkers{{
            {.feet = {200.0f, 140.0f}, .base_x = 200.0f, .base_y = 180.0f, .speed = 1.2f, .phase = 0.0f},
            {.feet = {340.0f, 220.0f}, .base_x = 340.0f, .base_y = 180.0f, .speed = 1.5f, .phase = 2.0f},
            {.feet = {480.0f, 150.0f}, .base_x = 480.0f, .base_y = 180.0f, .speed = 1.0f, .phase = 4.0f},
        }};
        neutrino::render_pos m_spark{340.0f, 180.0f};

        float m_elapsed = 0.0f;
        bool m_sorted = true;
    };

    class tutorial_app final : public neutrino::application {
    public:
        tutorial_app()
            : neutrino::application(make_config()) {
        }

    protected:
        std::unique_ptr<neutrino::base_scene> create_initial_scene() override {
            return std::make_unique<drawing_order_scene>();
        }

    private:
        static neutrino::application_config make_config() {
            neutrino::application_config cfg;
            cfg.title = "Neutrino Drawing Tutorial 02 - Drawing Order";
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
