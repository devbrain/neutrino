//
// How-to > Screens and transitions, recipe 62: Show a busy spinner while the game runs on
//
// A ball bounces over the stage. S saves: the game pushes an overlay with the save's work, done
// on another thread, and the overlay shows a spinner over the game, which keeps moving, until the
// work is done. The work here is a stand-in that sleeps for three seconds.
//
// Controls: S saves; Escape goes back to the cards (the overlay takes no keys: wait for it).
//

#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/painter.hh>
#include <neutrino/video/text.hh>

#include "stage.hh"
#include <tutorials.hh>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace {
    using namespace stage;
    using namespace std::chrono_literals;

    // A spinner of 12 spokes: the head moves on a spoke at a time, the others fade behind it.
    void draw_spinner(neutrino::render_pos centre, float seconds) {
        constexpr int spokes = 12;
        constexpr float turn = 1.0f;   // seconds per turn
        const int head = static_cast <int>(seconds / turn * spokes) % spokes;
        neutrino::line_params spoke{.width = 5.0f, .ends = neutrino::line_end::round};
        for (int i = 0; i < spokes; ++i) {
            const int behind = (head - i + spokes) % spokes;                       // 0 is the head
            const float angle = 6.2831853f * static_cast <float>(i) / spokes;     // clockwise from the top
            const neutrino::render_delta out{std::sin(angle), -std::cos(angle)};  // one unit along the spoke
            const auto alpha = static_cast <std::uint8_t>(255 - behind * 200 / (spokes - 1));
            spoke.width_gradient = {neutrino::color{240, 240, 240, alpha}};
            neutrino::draw_line(centre + 12.0f * out, centre + 26.0f * out, spoke);
        }
    }

    class busy_scene final : public neutrino::base_scene {
        public:
            busy_scene(std::future <void> work, std::string caption)
                : m_work(std::move(work)), m_caption(std::move(caption)) {
            }

            // An overlay: the game below keeps running and drawing.
            [[nodiscard]] neutrino::scene_flags flags() const override {
                return neutrino::scene_flags::none;
            }

            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot&) override {
                m_time += dt.count();
                if (!m_done && m_work.wait_for(std::chrono::seconds{0}) == std::future_status::ready) {
                    m_work.get();            // the work's exception, if it threw, ends the game here
                    m_done = true;           // pop once: more steps may run before the pop is done
                    neutrino::pop_scene();
                }
            }

            void render() override {
                neutrino::draw_rect_fill(screen, neutrino::color{0, 0, 0, 120});
                draw_spinner(neutrino::render_pos{screen_w / 2.0f, screen_h / 2.0f}, m_time);
                neutrino::draw_text(neutrino::point{screen_w / 2, screen_h / 2 + 40}, m_caption, m_font,
                                    {.align = neutrino::text_align::center});
            }

        private:
            std::future <void> m_work;
            std::string m_caption;
            neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
            float m_time = 0.0f;
            bool m_done = false;
    };

    // The game: a ball bouncing over the stage, which goes on bouncing while it saves.
    class game_scene final : public neutrino::base_scene {
        public:
            void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
                if (in.pressed(neutrino::key::escape)) {
                    neutrino::pop_scene();
                    return;
                }
                m_time += dt.count();
                if (in.pressed(neutrino::key::s)) {
                    neutrino::push_scene(std::make_unique <busy_scene>(
                        std::async(std::launch::async, [] { std::this_thread::sleep_for(3s); }), "SAVING"));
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
        .part = 62,
        .title = "A busy spinner as the game runs",
        .summary = "S saves: a spinner, and the game moves on",
        .make_scene = []() -> std::unique_ptr <neutrino::base_scene> { return std::make_unique <game_scene>(); }}};
}
