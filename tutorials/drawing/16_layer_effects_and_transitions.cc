//
// Neutrino Drawing Tutorial 16: Layer Effects and Transitions
//
// Two scenes, each switching to the other: the night lake, its scenery and its boat wobbling
// as if seen through warm air while the HUD over them stays still, and brix's board, a layer
// of its own turned in 3-D. Each key switches through one of neutrino's transitions, Doom's
// melt among them.
//
// Controls: M melt, C crossfade, F fade through black, W wipe, S slide, the arrows the wipe's
// and the slide's direction, Escape goes back to the cards.
//
// ==========================================================================================
// THEORY: A LAYER THROUGH A MESH
// ==========================================================================================
//
// A layer is combined as one quad: its texture on a rectangle, placed by its style -- moved,
// scaled, turned (tutorial 08). Give the style effects and the quad becomes a grid, as in
// draw_mesh() (tutorial 15): laid where the flat style put the layer, its corners moved by
// the effects, the texture drawn through it.
//
//      the flat style places the quad       the effects move its grid's corners
//        +-------------+                      +-------------+
//        |             |       ---->          )             )
//        |             |                      (             (
//        +-------------+                      +-------------+
//
// Nothing is drawn differently: the board is drawn into its layer once, and the layer's
// style turns it every frame. Tutorial 15 drew the same board into a texture and drew that
// through a mesh in render(); here the compositor does it, as it combines the layers.
//
// ==========================================================================================
// THEORY: ONE WAVE OVER SEVERAL LAYERS
// ==========================================================================================
//
// A wave moves each row of a grid sideways by a sine of the row's place on the grid. Two
// layers on the same rectangle, with the same grid and the same wave, have their rows in the
// same places and move them alike: a point of the boat and the point of the lake under it
// move together, and the boat stays on its water. The HUD has no effects and stays still.
// The scene keeps one wave and gives both layers a reference to it, so advancing it moves
// both.
//
// The flat style comes first: both layers are scaled up 2% about the screen's centre, so a
// row moved sideways never pulls the scenery's edge into the screen.
//
// ==========================================================================================
// THEORY: A TRANSITION
// ==========================================================================================
//
// replace_scene(next, t) keeps the window's last frame, the old picture, and makes the change
// at once: the old scene leaves, the new one enters and is drawn under the old picture, held
// still -- no fixed_update() -- until the transition ends. Each frame the transition draws
// the old picture, or part of it, over the new scene:
//
//   crossfade     the old picture fades out
//   fade_through  it fades to a colour, then the colour fades out
//   wipe          an edge moves across and uncovers the new scene
//   slide         the old picture slides out whole
//   melt          Doom's: it falls in 160 columns, each after a delay of its own
//
// Doom's melt counts in its 35 ticks a second. Each column waits 0 to 15 ticks: the first a
// random number of them, each next one its neighbour's wait, the same, one more or one fewer,
// kept within 0 to 15. Then it falls faster and faster -- 1, 2, 4, 8, 16 rows in its first
// ticks, 8 a tick after -- a row being 1/200 of the screen's height. The delays come from the
// melt's seed: the same seed falls the same way on every machine. A melt is given seed 0
// unless the game gives another, so this one counts its melts and gives each a seed of its
// own.
//
// ==========================================================================================
// HOW THIS SCENE IS BUILT
// ==========================================================================================
//
// - The lake: three layers, as in tutorial 06 -- the scenery, drawn once; the boat and the
//   buoys, in a 320x180 layer of their own; the HUD, redrawn when what it shows changes. The
//   scenery's and the boat's styles hold the same wave_horizontal, by std::ref.
// - The board: a 96x96 layer, drawn once (common/brix_board.hh), stretched onto 192x192 units
//   in the middle of the screen; its style holds a rotate_3d, by std::ref, whose angles
//   fixed_update() swings.
// - The switch: both scenes answer the same keys. What they share -- the direction, the next
//   melt's seed -- lives in a struct both hold, as the scenes themselves come and go.
//
// ==========================================================================================
// IN NEUTRINO
// ==========================================================================================
//
//   style_of(m_world).effects = {std::ref(m_wobble)};   // once: the scene owns m_wobble
//   m_wobble.advance(dt);                               // in fixed_update(): the layer moves
//
//   neutrino::replace_scene(make_board(m_switching), neutrino::melt{.seed = 7});
//   neutrino::replace_scene(make_lake(m_switching),
//                           neutrino::slide{.direction = neutrino::transition_direction::up});
//
// push_scene() and pop_scene() take a transition the same way. The built-ins are structs of
// fields with defaults: crossfade{} lasts half a second, fade_through{} a second through
// black, wipe{} and slide{} half a second to the left; melt{} has 160 columns at Doom's
// speed. Each is checked when it is given: a duration below 0 or a translucent colour stops
// the game there. A game's own transition is any type with update(), draw() and finished().
//
// ==========================================================================================
// TRY
// ==========================================================================================
//
// - Give the scenery's style no effects: the boat sways over still water.
// - Set the wave's grid to {1, 9}: nine rows, and the wave turns into a zigzag.
// - Give the melt 8 columns, or a speed of 0.25; give every melt seed 0, and they all fall
//   the same way.
// - fade_through{.color = {255, 255, 255, 255}}: a flash. Give it an alpha below 255 and see
//   what the check says.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/scene/builtin_transitions.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/painter/mesh_effects.hh>

#include <brix_board.hh>
#include <night_lake.hh>
#include <tutorials.hh>

#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace {
    using namespace night_lake;

    // ---- what the two scenes share ---------------------------------------------------------

    /// What both scenes show and use as they switch: the scenes come and go, this stays.
    struct switching {
        neutrino::transition_direction direction{neutrino::transition_direction::left};
        std::uint64_t next_seed{1};   ///< the next melt's
    };

    [[nodiscard]] std::string_view name_of(neutrino::transition_direction d) {
        switch (d) {
            case neutrino::transition_direction::left: return "LEFT";
            case neutrino::transition_direction::right: return "RIGHT";
            case neutrino::transition_direction::up: return "UP";
            case neutrino::transition_direction::down: return "DOWN";
        }
        return "";
    }

    /// The keys both scenes answer: Escape goes back to the cards, the arrows set the
    /// direction, and M, C, F, W and S replace the scene with @p make_other()'s through a
    /// transition. True when the scene was left.
    template<typename MakeOther>
    bool answer_keys(const neutrino::input_snapshot& in, switching& s, MakeOther make_other) {
        if (in.pressed(neutrino::key::escape)) {
            neutrino::pop_scene();
            return true;
        }
        if (in.pressed(neutrino::key::left)) s.direction = neutrino::transition_direction::left;
        if (in.pressed(neutrino::key::right)) s.direction = neutrino::transition_direction::right;
        if (in.pressed(neutrino::key::up)) s.direction = neutrino::transition_direction::up;
        if (in.pressed(neutrino::key::down)) s.direction = neutrino::transition_direction::down;

        neutrino::transition t;
        if (in.pressed(neutrino::key::m)) {
            t = neutrino::melt{.seed = s.next_seed++};
        } else if (in.pressed(neutrino::key::c)) {
            t = neutrino::crossfade{};
        } else if (in.pressed(neutrino::key::f)) {
            t = neutrino::fade_through{};
        } else if (in.pressed(neutrino::key::w)) {
            t = neutrino::wipe{.direction = s.direction};
        } else if (in.pressed(neutrino::key::s)) {
            t = neutrino::slide{.direction = s.direction};
        }
        if (!t) {
            return false;
        }
        neutrino::replace_scene(make_other(), std::move(t));
        return true;
    }

    /// The HUD both scenes draw: the scene's name and what it shows, the direction and the
    /// next melt's seed, and the keys.
    void draw_hud(neutrino::font_id font, std::string_view title, std::string_view what, const switching& s) {
        neutrino::clear();
        neutrino::draw_text(point{16, 16}, title, font, {.color = text_on, .scale = 2.0f});
        neutrino::draw_text(point{16, 38}, what, font, {.color = text_key});
        neutrino::draw_text(point{16, 54}, "DIRECTION " + std::string(name_of(s.direction)), font,
                            {.color = text_off});
        neutrino::draw_text(point{16, 66}, "NEXT MELT SEED " + std::to_string(s.next_seed), font, {.color = text_off});
        draw_key_bar(font, "M MELT  C CROSSFADE  F FADE  W WIPE  S SLIDE  ARROWS DIRECTION  ESC BACK");
    }

    /// What an on-demand HUD shows: it is drawn again when the direction or the seed changes.
    class shown_hud {
        public:
            /// Draws the HUD into @p layer if it must be.
            void draw(neutrino::layer_id layer, std::string_view title, std::string_view what, const switching& s) {
                if (!neutrino::needs_redraw(layer) && s.direction == m_direction && s.next_seed == m_seed) {
                    return;
                }
                m_direction = s.direction;
                m_seed = s.next_seed;
                WITH_LAYER(layer) {
                    draw_hud(m_font, title, what, s);
                }
            }

        private:
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
            neutrino::transition_direction m_direction{};
            std::uint64_t m_seed{0};
    };

    // ---- the scenes ----------------------------------------------------------------------

    [[nodiscard]] std::unique_ptr <neutrino::base_scene> make_lake(std::shared_ptr <switching> s);
    [[nodiscard]] std::unique_ptr <neutrino::base_scene> make_board(std::shared_ptr <switching> s);

    /// The scenery's and the boat's style: scaled up 2% about the screen's centre, then
    /// through a grid of one column and 120 rows, three units each.
    [[nodiscard]] neutrino::layer_style wobbled() {
        return {.scale = 1.02f, .grid = neutrino::grid_size{1, 120}};
    }

    /// The night lake, its scenery and its boat wobbling under a still HUD.
    class lake_scene final : public neutrino::base_scene {
        public:
            explicit lake_scene(std::shared_ptr <switching> s)
                : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand, .style = wobbled()})),
                  m_world(declare_layer({.size = neutrino::dim{world_w, world_h}, .style = wobbled()})),
                  m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_switching(std::move(s)) {
                // One wave, the scene's, in both styles: advancing it moves both.
                style_of(m_scenery).effects = {std::ref(m_wobble)};
                style_of(m_world).effects = {std::ref(m_wobble)};
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (answer_keys(in, *m_switching, [this] { return make_board(m_switching); })) {
                    return;
                }
                m_wobble.advance(dt);
                m_time += dt.count();
                m_sailed += sail_speed * dt.count();
            }

            void render() override {
                if (neutrino::needs_redraw(m_scenery)) {
                    WITH_LAYER(m_scenery) {
                        draw_scenery();
                    }
                }
                WITH_LAYER(m_world) {
                    draw_buoys(m_sailed, m_time);
                    draw_boat(world_w / 2, waterline + bob(m_time), 1);
                }
                m_shown.draw(m_hud, "THE NIGHT LAKE", "THE SCENERY AND THE BOAT: ONE WAVE IN BOTH STYLES",
                             *m_switching);
            }

        private:
            static constexpr float sail_speed = 20.0f;  // the buoys go by, in world pixels a second

            neutrino::layer_id m_scenery;
            neutrino::layer_id m_world;
            neutrino::layer_id m_hud;
            shown_hud m_shown;
            std::shared_ptr <switching> m_switching;
            neutrino::wave_horizontal m_wobble{.amplitude = 2.5f, .frequency = 3.0f, .speed = 0.4f};
            float m_time{0.0f};
            float m_sailed{0.0f};
    };

    // The board: 96x96 pixels stretched onto 192x192 units, in the middle of the screen.
    constexpr neutrino::render_rect board_place{(screen_w - 2 * brix_board::pixels) / 2, 76, 2 * brix_board::pixels,
                               2 * brix_board::pixels};
    constexpr color board_background{18, 20, 30, 255};

    /// brix's board, a layer of its own, turned in 3-D by its style.
    class board_scene final : public neutrino::base_scene {
        public:
            explicit board_scene(std::shared_ptr <switching> s)
                : m_back(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_board(declare_layer({.size = neutrino::dim{brix_board::pixels, brix_board::pixels},
                                         .redraw = neutrino::redraw_mode::on_demand,
                                         .style = {.destination = board_place}})),
                  m_hud(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
                  m_switching(std::move(s)) {
                // The turn is the scene's: fixed_update() swings its angles, the style follows.
                style_of(m_board).effects = {std::ref(m_turn)};
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (answer_keys(in, *m_switching, [this] { return make_lake(m_switching); })) {
                    return;
                }
                m_time += static_cast <double>(dt.count());
                m_turn.yaw = 35.0f * static_cast <float>(std::sin(0.8 * m_time));
                m_turn.pitch = 25.0f * static_cast <float>(std::sin(0.6 * m_time));
            }

            void render() override {
                if (neutrino::needs_redraw(m_back)) {
                    WITH_LAYER(m_back) {
                        neutrino::draw_rect_fill(screen, board_background);
                    }
                }
                // Drawn once, in the layer's own 96x96 pixels; again only if the GPU loses it.
                if (neutrino::needs_redraw(m_board)) {
                    WITH_LAYER(m_board) {
                        brix_board::draw();
                    }
                }
                m_shown.draw(m_hud, "BRIX'S BOARD", "A 96X96 LAYER, ROTATE_3D IN ITS STYLE", *m_switching);
            }

        private:
            neutrino::layer_id m_back;
            neutrino::layer_id m_board;
            neutrino::layer_id m_hud;
            shown_hud m_shown;
            std::shared_ptr <switching> m_switching;
            neutrino::rotate_3d m_turn{.shade = 0.5f};
            double m_time{0.0};
    };

    std::unique_ptr <neutrino::base_scene> make_lake(std::shared_ptr <switching> s) {
        return std::make_unique <lake_scene>(std::move(s));
    }

    std::unique_ptr <neutrino::base_scene> make_board(std::shared_ptr <switching> s) {
        return std::make_unique <board_scene>(std::move(s));
    }

    const tutorials::registration card{{
        .part = 16,
        .title = "Layer Effects and Transitions",
        .summary = "A wobbling lake, a turning board, and a melt between them",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> {
            return make_lake(std::make_shared <switching>());
        }}};
}
