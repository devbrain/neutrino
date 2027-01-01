#pragma once
//
// The demoscene tests' harness: the gallery's launcher run headless, an effect stepped as the
// application steps it, the window's and an effect's pictures and their hashes, the cards and
// their variants, and the pixels a screen of indices lights.
//
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effects.hh>
#include <gallery/effect_base.hh>
#include <gallery/launcher.hh>
#include <neutrino/application.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/text/font.hh>
#include <screen/screen.hh>
#include <sdlpp/events/events.hh>
#include <text/text_mode_canvas.hh>

namespace demoscene::test {
    /// The launcher started as `neutrino_demo_demoscene <arguments>` on the dummy drivers.
    /// Frames run as SDL's main loop runs them: the queued events first (scene transitions are
    /// events), then an iteration.
    class launcher_run {
        public:
            explicit launcher_run(std::vector <std::string> arguments)
                : m_arguments(std::move(arguments)) {
                m_arguments.insert(m_arguments.begin(), "neutrino_demo_demoscene");
                std::vector <char*> argv;
                for (std::string& a : m_arguments) {
                    argv.push_back(a.data());
                }
                argv.push_back(nullptr);
                auto* base = neutrino::detail::application_access::base(m_app);
                base->init_sdl_();
                base->on_init(static_cast <int>(m_arguments.size()), argv.data());
                try {
                    point_at(639, 399);         // away from the status bar and the cards
                } catch (...) {
                    base->on_quit();
                    base->shutdown_sdl_();
                    throw;
                }
            }

            ~launcher_run() {
                auto* base = neutrino::detail::application_access::base(m_app);
                base->on_quit();
                base->shutdown_sdl_();
            }

            launcher_run(const launcher_run&) = delete;
            launcher_run& operator =(const launcher_run&) = delete;

            /// @p n frames. sdlpp paces every iteration to the config's target_fps (60, the
            /// default), so each frame but the first after the start runs at least one fixed
            /// step: the scenes act on a key in the frame it is pressed in.
            void frames(int n) {
                for (int i = 0; i < n && running(); ++i) {
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {
                        feed(e);
                    }
                    neutrino::detail::application_access::base(m_app)->on_iterate();
                }
            }

            /// A key pressed in one frame and let go in the next.
            void press(SDL_Scancode scancode) {
                key(scancode, true);
                frames(1);
                key(scancode, false);
                frames(1);
            }

            /// The pointer moved to @p x, @p y in render units (the window is twice as large)
            /// in SDL's mouse state, which the application reads the pointer from; the motion
            /// comes as an event in the next frame. The pointer starts at the bottom right
            /// corner, where no card is and the status bar does not show.
            void point_at(float x, float y) {
                int count = 0;
                SDL_Window** const windows = SDL_GetWindows(&count);
                if (windows == nullptr || count == 0) {
                    SDL_free(windows);
                    throw std::logic_error("launcher_run: no window to point in");
                }
                SDL_WarpMouseInWindow(windows[0], 2 * x, 2 * y);
                SDL_free(windows);
            }

            /// A left click at @p x, @p y in render units: the mouse moves there (point_at()) in
            /// one frame, is pressed in the next and let go in the one after.
            void click(float x, float y) {
                point_at(x, y);
                frames(1);
                SDL_Event e{};
                for (const bool down : {true, false}) {
                    e = SDL_Event{};
                    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                    e.button.button = SDL_BUTTON_LEFT;
                    e.button.down = down;
                    e.button.clicks = 1;
                    e.button.x = 2 * x;
                    e.button.y = 2 * y;
                    feed(e);
                    frames(1);
                }
            }

            [[nodiscard]] bool running() const {
                return m_app.is_running();
            }

            /// The number of the effect on screen; none while the cards are.
            [[nodiscard]] std::optional <int> shown() const {
                return m_app.shown_effect();
            }

        private:
            void key(SDL_Scancode scancode, bool down) {
                SDL_Event e{};
                e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                e.key.scancode = scancode;
                e.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
                e.key.down = down;
                feed(e);
            }

            void feed(const SDL_Event& e) {
                neutrino::detail::application_access::base(m_app)->on_event(sdlpp::event(e));
            }

            std::vector <std::string> m_arguments;
            demoscene::launcher m_app;
    };

    /// Every character of @p text has a glyph of its own in @p font: none draws as '?'.
    void check_glyphs(neutrino::font_id font, std::string_view text);

    /// One update of @p effect over @p seconds, @p k pressed in it, or let go if @p released.
    void step(demoscene::effect_base& effect, float seconds, std::optional <neutrino::key> k = {},
              bool released = false);

    /// Frame @p frame, counted from 0, of a program run at @p rate frames a second: the first a
    /// frame and a half long, the others a frame; @p k pressed in it, or let go if @p released.
    void step_frame(demoscene::effect_base& effect, int rate, int frame, std::optional <neutrino::key> k = {},
                    bool released = false);

    /// A second of @p effect as the application runs it: 120 fixed ticks.
    void tick_second(demoscene::effect_base& effect);

    /// The card numbered @p number; none if no card has it.
    const demoscene::effect_info* find_card(int number);

    /// The effect card @p number makes; none if no card has it.
    std::unique_ptr <demoscene::effect_base> make_card(int number);

    /// Card @p number's variant @p variant: Space pressed that many times, on no time.
    std::unique_ptr <demoscene::effect_base> make_variant(int number, int variant);

    /// @p file, an effect's source file as the status bar names it, is a source of the gallery's
    /// effects, there, with glyphs in @p hud, the HUD's font.
    void check_source_file(std::string_view file, const neutrino::font& hud);

    /// What check_variants() saw: how many different formulas and source files the variants
    /// show. A program's own file each, but for variants that are modes of one program.
    struct variants_shown {
        std::size_t formulas = 0;
        std::size_t files = 0;

        friend bool operator==(const variants_shown&, const variants_shown&) = default;
        friend std::ostream& operator<<(std::ostream& out, const variants_shown& v) {
            return out << "{formulas " << v.formulas << ", files " << v.files << "}";
        }
    };

    /**
     * Shows each variant of card @p number in turn, Space moving to the next, and checks that each
     * one's description starts with its program in @p programs, that the descriptions differ,
     * that each names a source file (check_source_file()), and that Space comes back round to the
     * first.
     */
    variants_shown check_variants(int number, std::initializer_list <std::string_view> programs);

    /// Whether @p a and @p b show as the same colour: their red, green and blue.
    bool same_rgb(const neutrino::color& a, const neutrino::color& b);

    /// The colour of DAC entry @p i as the BIOS loads it: one of the EGA's 64.
    [[nodiscard]] neutrino::color ega(int i);

    /// Whether the pixel at (@p x, @p y) of @p screen, as last scanned out, is @p c.
    [[nodiscard]] bool shows(const demoscene::text_mode_canvas& screen, int x, int y, const neutrino::color& c);

    /// The window's picture, in RGB24.
    neutrino::image window_image();

    /// The colour of pixel (@p x, @p y) of @p rgb, an RGB24 image.
    neutrino::color pixel_at(const neutrino::image& rgb, std::size_t x, std::size_t y);

    /// How a screen shows on the window: stretched over it, or at its own aspect, as large as the
    /// window holds, in its middle.
    enum class fit { stretch, aspect };

    /// The window's picture as a screen of @p grid pixels shows on it, fitted as @p how says: each
    /// pixel the colour at the middle of its block, row by row.
    std::vector <neutrino::color> window_shot(neutrino::dim grid, fit how = fit::stretch);

    /// FNV-1a over the red, green and blue of @p pixels, in order.
    std::uint32_t fnv1a(const std::vector <neutrino::color>& pixels);

    /// FNV-1a over @p bytes.
    std::uint32_t fnv1a(std::span <const std::uint8_t> bytes);

    /// What @p effect draws on a target texture of @p size, filling it: its pixels row by row.
    std::vector <neutrino::color> drawn(launcher_run& run, demoscene::effect_base& effect, neutrino::dim size);
    /// What @p s shows on a target of @p size, as drawn() gives an effect's.
    std::vector <neutrino::color> screen_shot(launcher_run& run, demoscene::screen& s, neutrino::dim size);

    /// A frame of a reference run, counted from 0, and FNV-1a over the red, green and blue of its
    /// pixels, row by row. The reference runs pressed the keys at the frames the tests press them
    /// at: Bas's programs built with BP7 and his units, and the other Pascal programs with BP7 and
    /// the units their archives hold, run in an emulated PC, from the frame each started at;
    /// Gardhage's built from his source on a fixed clock of 60 Hz; Turpeau's built from his source
    /// on a fixed clock of 70 Hz; X-Sharp's DEMO1 built from its sources with Open Watcom C, run
    /// in an emulated PC.
    struct frame_hash {
        int frame;
        std::uint32_t hash;
    };

    /// A key pressed for a frame, counted from 0, or let go in it.
    struct frame_key {
        int frame;
        neutrino::key key;
        bool released = false;
    };

    /// Runs @p effect a frame a step at @p rate frames a second, the first step a frame and a half,
    /// pressing or letting go @p keys before their frames, and checks what it draws after each of
    /// @p frames.
    void check_frames(launcher_run& run, demoscene::effect_base& effect, int rate, neutrino::dim size,
                      std::vector <frame_key> keys, std::vector <frame_hash> frames);

    /// What @p screen, @p width pixels a row, lights: x, y and index, row by row.
    std::vector <std::array <int, 3>> lit_pixels(std::span <const std::uint8_t> screen, int width);

    /// The columns of row @p y of @p screen, @p width a row, in colour @p c.
    std::vector <int> columns_in(std::span <const std::uint8_t> screen, int width, int y, std::uint8_t c);

    /// Pascal's round: halves away from zero.
    int pascal_round(double v);
}
