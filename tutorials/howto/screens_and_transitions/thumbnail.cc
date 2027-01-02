//
// How-to > Screens and transitions, recipe 68: Take a thumbnail for a save slot
//
// A ball bounces over the stage. F5 takes a small picture of the game, saves it, and opens the
// save menu over the frozen game, with the picture in the first of its three slots.
//
// Controls: F5 opens the save menu, Escape closes it; Escape in the game goes back to the cards.
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/image.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>
#include <neutrino/video/texture.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace {
    using namespace stage;

    // A small copy of what the window shows now. Call it where a scene is not being drawn:
    // fixed_update(), an event handler.
    [[nodiscard]] std::optional <neutrino::texture> make_thumbnail(neutrino::dim size) {
        std::optional <neutrino::texture> shot = neutrino::texture::from_image(neutrino::screenshot());
        std::optional <neutrino::texture> small = neutrino::texture::create(size, neutrino::texture_access::target);
        if (!shot || !small) {
            return std::nullopt;
        }
        shot->set_filter(neutrino::texture_filter::linear);   // smoother when shrunk
        small->compose([&] {
            neutrino::draw_texture(*shot, neutrino::rect{0, 0, size.width, size.height});
        });
        // Kept as a fixed texture: a target texture loses what it holds at a device reset. Its
        // producer keeps the picture, and gives a copy of it after one.
        auto picture = std::make_shared <const neutrino::image>(small->to_image());
        return neutrino::texture::from_image(*picture, [picture] { return neutrino::copy_image(*picture); });
    }

    class save_menu_scene final : public neutrino::base_scene {
        public:
            explicit save_menu_scene(std::optional <neutrino::texture> thumbnail)
                : m_thumbnail(std::move(thumbnail)) {
            }

            [[nodiscard]] neutrino::scene_flags flags() const override {
                return neutrino::scene_flags::pauses_below;
            }

            void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 150});
                neutrino::draw_text(neutrino::point{screen_w / 2, 40}, "SAVE GAME", m_font,
                                    {.align = neutrino::text_align::center, .scale = 2.0f});
                for (int slot = 0; slot < 3; ++slot) {
                    const neutrino::rect frame{60 + slot * 180, 120, 160, 90};
                    neutrino::draw_rect_fill(frame, neutrino::color{30, 30, 40});
                    if (slot == 0 && m_thumbnail) {
                        neutrino::draw_texture(*m_thumbnail, frame);
                    } else {
                        neutrino::draw_text(neutrino::point{frame.x + 80, frame.y + 37}, "EMPTY", m_font,
                                            {.color = neutrino::colors::gray, .align = neutrino::text_align::center});
                    }
                    neutrino::draw_rect(neutrino::rect{frame.x - 2, frame.y - 2, frame.w + 4, frame.h + 4},
                                        slot == 0 ? neutrino::colors::gold : neutrino::colors::dim_gray);
                    neutrino::draw_text(neutrino::point{frame.x, frame.y + 100}, "SLOT " + std::to_string(slot + 1),
                                        m_font);
                }
            }

        private:
            std::optional <neutrino::texture> m_thumbnail;
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
    };

    // The game: a ball bouncing over the stage, and F5 to save it.
    class game_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                if (in.pressed(neutrino::key::f5)) {
                    // The picture first: the menu is not on the screen yet.
                    std::optional <neutrino::texture> thumbnail = make_thumbnail(neutrino::dim{160, 90});
                    neutrino::push_scene(std::make_unique <save_menu_scene>(std::move(thumbnail)));
                }
            }

            void render() override {
                draw_game(m_time, m_font);
            }

        private:
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
    };

    const tutorials::registration card{{
        .part = 68,
        .title = "Take a thumbnail for a save slot",
        .summary = "F5: the save menu, with a picture of the game",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <game_scene>(); }}};
}
