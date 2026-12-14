//
// Neutrino Drawing Tutorial 04: Offscreen Render Textures
//
// A target texture is a picture the GPU draws into. You make it once with compose(), then
// draw it with draw_texture() as often as you like: anywhere, scaled, turned and tinted.
// This program uses two, one for each job a texture does that a layer (part 6) does not:
//
// 1. A picture used many times. One drone is drawn once into a 32x32 texture, in white and
//    greys, so a tint colours it. Every frame draws that texture six times, each copy turned
//    and tinted its own way, one of them at twice the size.
// 2. A small picture of something big. The minimap: the land, drawn once at a fifth of its
//    size into a 128x72 texture. Every frame draws it into a corner, and the moving blips
//    over it.
//
// And the rule every target texture follows: say how to draw it again. The GPU can lose what
// a target texture holds (a device reset: a driver update, a laptop switching GPUs, Android
// sending the app to the background). The engine then makes the texture again, empty, and
// calls the restorer it was given with on_lost(). A target texture without one ends the
// application at a reset. A restorer draws from the state the program has now, not the one
// it had at the start: after Space has made new land, a reset must bring back the new land.
//
// The sky, the hills and the ground are drawn every frame, straight onto the screen. A
// backdrop that fills the screen is a layer's job: an on-demand layer keeps it between
// frames and says when to draw it again (part 6).
//
// Controls: arrows or WASD move the ship, Space makes new land, Escape quits.
//

#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_transitions.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>
#include <neutrino/video/texture/texture.hh>

#include <neutrino/entry_point.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

namespace {
    using neutrino::circle;
    using neutrino::color;
    using neutrino::point;
    using neutrino::rect;
    using neutrino::render_pos;
    using neutrino::render_rect;

    constexpr int logical_width = 640;
    constexpr int logical_height = 360;
    constexpr int window_width = 1280;
    constexpr int window_height = 720;

    /// The top of the landing strip.
    constexpr int ground_y = logical_height - 30;

    /// The minimap shows the screen at a fifth of its size, in the top-right corner.
    constexpr int minimap_scale = 5;
    constexpr neutrino::dim minimap_size{logical_width / minimap_scale, logical_height / minimap_scale};
    constexpr rect minimap_place{logical_width - minimap_size.width - 16, 16, minimap_size.width, minimap_size.height};

    /// The drone picture's side, in pixels.
    constexpr int drone_size = 32;

    const color sky{12, 16, 28, 255};
    const color star{200, 205, 225, 255};
    const color far_hill{20, 26, 45, 255};
    const color near_hill{15, 20, 36, 255};
    const color ground{30, 40, 60, 255};
    const color banner{0, 0, 0, 180};

    // ---- text ----------------------------------------------------------------------------

    /// The 8x8 BIOS font, registered while this lives; it converts to the font_id that
    /// draw_text() takes.
    class bios_text {
        public:
            bios_text()
                : m_font(neutrino::register_font(neutrino::bios_font::cga_8x8,
                                                 neutrino::atlas_texture_format::automatic,
                                                 neutrino::texture_filter::nearest)) {
            }

            ~bios_text() {
                neutrino::unregister_font(m_font);
            }

            bios_text(const bios_text&) = delete;
            bios_text& operator =(const bios_text&) = delete;

            operator neutrino::font_id() const noexcept {
                return m_font;
            }

        private:
            neutrino::font_id m_font;
    };

    // ---- the land ------------------------------------------------------------------------

    struct hill {
        point centre;
        int radius;
        color colour;
    };

    /// What the screen and the minimap show behind the ship and the drones.
    struct land {
        std::vector <point> stars;
        std::vector <hill> hills;
    };

    /// New land from @p seed: the same seed always gives the same land, so a restorer can
    /// draw it again from the land the program keeps.
    [[nodiscard]] land make_land(unsigned seed) {
        std::mt19937 random(seed);
        land made;
        std::uniform_int_distribution <int> star_x(0, logical_width - 1);
        std::uniform_int_distribution <int> star_y(0, ground_y - 60);
        for (int i = 0; i < 200; ++i) {
            made.stars.push_back(point{star_x(random), star_y(random)});
        }
        // Two rows of round hills, centred below the screen so only their tops show.
        std::uniform_int_distribution <int> step(70, 150);
        std::uniform_int_distribution <int> far_radius(120, 210);
        std::uniform_int_distribution <int> near_radius(110, 190);
        for (int x = -60; x <= logical_width + 60; x += step(random)) {
            made.hills.push_back(hill{point{x, logical_height + 40}, far_radius(random), far_hill});
        }
        for (int x = -20; x <= logical_width + 60; x += step(random)) {
            made.hills.push_back(hill{point{x, logical_height + 60}, near_radius(random), near_hill});
        }
        return made;
    }

    /// Draws @p l at 1 / @p scale of its size, from the top-left of the target bound now: the
    /// screen at 1, the minimap's texture at minimap_scale. The minimap leaves the stars out.
    void draw_land(const land& l, int scale) {
        neutrino::draw_rect_fill(rect{0, 0, logical_width / scale, logical_height / scale}, sky);
        if (scale == 1) {
            for (const point& p : l.stars) {
                neutrino::draw_point(p, star);
            }
        }
        for (const hill& h : l.hills) {
            neutrino::draw_circle_fill(circle{point{h.centre.x / scale, h.centre.y / scale}, h.radius / scale},
                                       h.colour);
        }
        const int top = ground_y / scale;
        neutrino::draw_rect_fill(rect{0, top, logical_width / scale, (logical_height - ground_y) / scale}, ground);
        neutrino::draw_line(point{0, top}, point{logical_width / scale, top}, neutrino::colors::cyan);
    }

    // ---- the drone -----------------------------------------------------------------------

    /// One drone, in white and greys so that a tint gives it its colour: four rotors on two
    /// crossed arms, a body, and a black eye that shows which way it faces (a tint leaves
    /// black black). Drawn from the top-left of the target bound now.
    void draw_drone() {
        const color arm{150, 150, 150, 255};
        constexpr int c = drone_size / 2;
        neutrino::draw_line(point{6, 6}, point{25, 25}, arm);
        neutrino::draw_line(point{25, 6}, point{6, 25}, arm);
        for (const point rotor : {point{6, 6}, point{25, 6}, point{6, 25}, point{25, 25}}) {
            neutrino::draw_circle(circle{rotor, 5}, neutrino::colors::white);
        }
        neutrino::draw_circle_fill(circle{point{c, c}, 7}, neutrino::colors::white);
        neutrino::draw_circle(circle{point{c, c}, 7}, arm);
        neutrino::draw_circle_fill(circle{point{c, c - 3}, 2}, neutrino::colors::black);
    }

    /// Where one drone flies: an ellipse about @c centre, and how its copy of the picture is
    /// drawn.
    struct flight {
        render_pos centre;
        float radius_x;
        float radius_y;
        float speed;    ///< radians per second along the ellipse
        float phase;    ///< radians, where it starts
        float spin;     ///< degrees per second it turns
        float size;     ///< the copy's side, in pixels: drone_size is the picture 1:1
        color tint;
    };

    const std::array <flight, 6> flights{{
        {render_pos{140.0f, 100.0f}, 40.0f, 40.0f, 1.5f, 0.0f, 90.0f, drone_size, color{231, 76, 60, 255}},
        {render_pos{320.0f, 220.0f}, 80.0f, 30.0f, 1.0f, 1.0f, -60.0f, drone_size, color{241, 196, 15, 255}},
        {render_pos{460.0f, 120.0f}, 50.0f, 50.0f, 1.2f, 2.0f, 120.0f, drone_size, color{52, 152, 219, 255}},
        {render_pos{220.0f, 260.0f}, 60.0f, 20.0f, 0.8f, 3.0f, 45.0f, drone_size, color{155, 89, 182, 255}},
        {render_pos{540.0f, 240.0f}, 30.0f, 60.0f, 1.4f, 4.0f, -150.0f, drone_size, color{26, 188, 156, 255}},
        {render_pos{320.0f, 110.0f}, 120.0f, 25.0f, 0.5f, 5.0f, 20.0f, 2.0f * drone_size, color{230, 126, 34, 255}},
    }};

    // ---- the scene -----------------------------------------------------------------------

    class render_texture_scene final : public neutrino::base_scene {
        public:
            void on_enter() override {
                m_land = make_land(m_seed);

                // 1. The drone: drawn once, drawn again only if the GPU loses it.
                m_drone = neutrino::texture::create(neutrino::dim{drone_size, drone_size},
                                                    neutrino::texture_access::target);
                if (m_drone) {
                    m_drone->compose(draw_drone);
                    m_drone->on_lost([](neutrino::texture& t) { t.compose(draw_drone); });
                }

                // 2. The minimap: drawn again when the land changes, or the GPU loses it. The
                //    restorer draws the land the program has when the reset comes.
                m_minimap = neutrino::texture::create(minimap_size, neutrino::texture_access::target);
                if (m_minimap) {
                    bake_minimap(*m_minimap);
                    m_minimap->on_lost([this](neutrino::texture& t) { bake_minimap(t); });
                }
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                if (in.pressed(neutrino::key::space)) {
                    m_land = make_land(++m_seed);
                    if (m_minimap) {
                        bake_minimap(*m_minimap);
                    }
                }

                const float seconds = dt.count();
                m_time += seconds;

                constexpr float ship_speed = 180.0f;
                if (in.held(neutrino::key::right) || in.held(neutrino::key::d)) m_ship.x += ship_speed * seconds;
                if (in.held(neutrino::key::left) || in.held(neutrino::key::a)) m_ship.x -= ship_speed * seconds;
                if (in.held(neutrino::key::down) || in.held(neutrino::key::s)) m_ship.y += ship_speed * seconds;
                if (in.held(neutrino::key::up) || in.held(neutrino::key::w)) m_ship.y -= ship_speed * seconds;
                m_ship.x = std::clamp(m_ship.x, 16.0f, static_cast <float>(logical_width) - 16.0f);
                m_ship.y = std::clamp(m_ship.y, 16.0f, static_cast <float>(ground_y) - 16.0f);
            }

            void render() override {
                draw_land(m_land, 1);
                draw_drones();
                draw_ship();
                draw_minimap();
                draw_banner();
            }

        private:
            /// Where drone @p f is now.
            [[nodiscard]] render_pos position_of(const flight& f) const {
                const float a = m_time * f.speed + f.phase;
                return render_pos{f.centre.x + f.radius_x * std::cos(a), f.centre.y + f.radius_y * std::sin(a)};
            }

            /// The minimap's picture: the land at a fifth of its size, and a frame.
            void bake_minimap(neutrino::texture& t) const {
                t.compose([this] {
                    draw_land(m_land, minimap_scale);
                    neutrino::draw_rect(rect{0, 0, minimap_size.width, minimap_size.height},
                                        color{200, 210, 230, 255});
                });
            }

            /// Six copies of one picture, each turned and tinted its own way.
            void draw_drones() const {
                if (!m_drone) {
                    return;
                }
                for (const flight& f : flights) {
                    const render_pos at = position_of(f);
                    const render_rect place{at.x - f.size / 2.0f, at.y - f.size / 2.0f, f.size, f.size};
                    neutrino::draw_texture(*m_drone, place,
                                           {.rotation_degrees = std::fmod(m_time * f.spin, 360.0f), .tint = f.tint});
                }
            }

            void draw_ship() const {
                const render_rect body{m_ship.x - 12.0f, m_ship.y - 12.0f, 24.0f, 24.0f};
                neutrino::draw_rect_fill(body, color{46, 204, 113, 255});
                neutrino::draw_rect(body, neutrino::colors::white);
                neutrino::draw_cross(m_ship, 4.0f, 1.0f, neutrino::colors::black);
            }

            /// The baked minimap in its corner, then the blips, drawn every frame over it.
            void draw_minimap() const {
                if (!m_minimap) {
                    return;
                }
                neutrino::draw_texture(*m_minimap, minimap_place);
                const auto on_minimap = [](render_pos p) {
                    return render_pos{static_cast <float>(minimap_place.x) + p.x / minimap_scale,
                                      static_cast <float>(minimap_place.y) + p.y / minimap_scale};
                };
                for (const flight& f : flights) {
                    neutrino::draw_circle_fill(on_minimap(position_of(f)), 1.5f, f.tint);
                }
                neutrino::draw_circle_fill(on_minimap(m_ship), 2.0f, neutrino::colors::lime_green);
            }

            void draw_banner() const {
                constexpr std::string_view help = "arrows or wasd: move   space: new land   esc: quit";
                const neutrino::dim size = neutrino::measure(help, m_font);
                neutrino::draw_rect_fill(rect{16, 16, size.width + 12, size.height + 10}, banner);
                neutrino::draw_text(point{22, 21}, help, m_font);
            }

            bios_text m_font;
            std::optional <neutrino::texture> m_drone;
            std::optional <neutrino::texture> m_minimap;

            unsigned m_seed = 42;
            land m_land;
            render_pos m_ship{320.0f, 200.0f};
            float m_time = 0.0f;
    };

    class tutorial_app final : public neutrino::application {
        public:
            tutorial_app()
                : neutrino::application(make_config()) {
            }

        protected:
            std::unique_ptr <neutrino::base_scene> create_initial_scene() override {
                return std::make_unique <render_texture_scene>();
            }

        private:
            static neutrino::application_config make_config() {
                neutrino::application_config cfg;
                cfg.title = "Neutrino Drawing Tutorial 04 - Offscreen Render Textures";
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
