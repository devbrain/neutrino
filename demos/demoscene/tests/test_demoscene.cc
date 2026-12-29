//
// The demoscene gallery's launcher, run headless through its real SDL lifecycle: every effect
// opens, runs, and goes back to the cards on Escape; Tab and Backspace step between effects;
// every card's text has glyphs in the fonts that draw it. Also the emulated VGA text screen the
// text-mode scrollers draw on, the variants a card cycles, the scrollers' and the stretchers'
// keys, the ports on the plasma, copper, spiral and metaballs cards against their programs
// written again here, and the burning cubes against what their programs showed.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <initializer_list>
#include <limits>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <bas_3d.hh>
#include <bas_logo.hh>
#include <bas_pictures.hh>
#include <bas_program.hh>
#include <effects.hh>
#include <effects/variants_effect.hh>
#include <effects/dwitter/dwitter_program.hh>
#include <effects/fire/fires.hh>
#include <effects/palette_fades/palette_fades.hh>
#include <effects/particles/particles.hh>
#include <effects/shaded_solids/solid_fills.hh>
#include <effects/shaded_solids/solids.hh>
#include <effects/plasma/table_plasma.hh>
#include <effects/text_mode/retrace_scroller.hh>
#include <gallery_scene.hh>
#include <launcher.hh>
#include <mode13h_program.hh>
#include <oldskewlish_gfx.hh>
#include <tunnel_texture.hh>
#include <retrace_clock.hh>
#include <retro_color.hh>
#include <retro_font.hh>
#include <retro_gfx.hh>
#include <retro_image.hh>
#include <retro_model.hh>
#include <retro_poly.hh>
#include <retro_program.hh>
#include <retro_random.hh>
#include <text_mode_canvas.hh>
#include <turbo_pascal_real.hh>
#include <neutrino/application.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/text/font.hh>
#include <sdlpp/events/events.hh>

namespace {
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

            /// A left click at @p x, @p y in render units (the window is twice as large): the
            /// mouse moves there, is pressed in one frame and let go in the next.
            void click(float x, float y) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_MOTION;
                e.motion.x = 2 * x;
                e.motion.y = 2 * y;
                feed(e);
                frames(1);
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

    /// The code points of UTF-8 @p text.
    [[nodiscard]] std::u32string code_points(std::string_view text) {
        std::u32string out;
        for (std::size_t i = 0; i < text.size();) {
            const auto lead = static_cast <unsigned char>(text[i]);
            const std::size_t n = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
            REQUIRE(i + n <= text.size());
            char32_t cp = n == 1 ? lead : lead & (0x7Fu >> n);
            for (std::size_t k = 1; k < n; ++k) {
                cp = (cp << 6) | (static_cast <unsigned char>(text[i + k]) & 0x3Fu);
            }
            out += cp;
            i += n;
        }
        return out;
    }

    /// Every character of @p text has a glyph of its own in @p font: none draws as '?'.
    void check_glyphs(neutrino::font_id font, std::string_view text) {
        for (const char32_t cp : code_points(text)) {
            CAPTURE(text);
            CAPTURE(static_cast <std::uint32_t>(cp));
            CHECK(neutrino::has_glyph(font, cp));
        }
    }
}

TEST_SUITE("demoscene::launcher") {
    TEST_CASE("every effect's card is registered, numbered 1 to 58 in order") {
        std::vector <int> numbers;
        for (const demoscene::effect_info* e : demoscene::all()) {
            numbers.push_back(e->number);
        }
        std::vector <int> expected;
        for (int n = 1; n <= 58; ++n) {
            expected.push_back(n);
        }
        CHECK(numbers == expected);
    }

    TEST_CASE("every card's text has glyphs: the cards' in the BIOS font, the HUD's in its font") {
        launcher_run run({});                   // fonts and effects need the application
        const neutrino::font cards = neutrino::font::create(neutrino::bios_font::cga_8x8);
        const neutrino::font hud = demoscene::make_hud_font();
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            // The card: its number and program, its name, its description
            check_glyphs(cards, "EFFECT 0123456789 \u00B7 ");
            for (const std::string_view text : {e->original_file, e->name, e->description}) {
                check_glyphs(cards, text);
            }
            for (const std::string_view text : {e->name, e->original_file, e->author, e->math_formula,
                                                e->description, e->controls_hint}) {
                check_glyphs(hud, text);
            }
        }
        // The attractors' own text, which changes with the attractor shown: Space shows the next
        std::set <std::string> formulas;
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->name == "3D Strange Attractors";
        });
        REQUIRE(card != effects.end());
        const std::unique_ptr <demoscene::effect_base> attractors = (*card)->make_effect();
        neutrino::input_snapshot space;
        space.set_key(neutrino::key::space, neutrino::button_state{.pressed = true, .released = false, .held = true});
        for (int i = 0; i < 4; ++i) {
            check_glyphs(hud, attractors->math_formula());
            check_glyphs(hud, attractors->description());
            formulas.emplace(attractors->math_formula());
            attractors->update(neutrino::sim_duration(1.0f / 60.0f), space);
        }
        CHECK(formulas.size() == 4);
    }

    TEST_CASE("each effect opens from the command line and runs; Escape goes back to the cards") {
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            launcher_run run({std::to_string(e->number)});
            run.frames(20);
            REQUIRE(run.running());
            CHECK(run.shown() == e->number);
            run.press(SDL_SCANCODE_ESCAPE);     // the gallery pops itself: the cards
            run.frames(3);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("in an effect, Tab and Page Down show the next, Backspace and Page Up the one before, around the ends") {
        launcher_run run({"1"});
        run.frames(5);
        REQUIRE(run.shown() == 1);
        run.press(SDL_SCANCODE_BACKSPACE);
        CHECK(run.shown() == 58);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_PAGEDOWN);
        CHECK(run.shown() == 3);
        run.press(SDL_SCANCODE_PAGEUP);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_F1);             // the HUD hides; the effect stays
        run.frames(5);
        CHECK(run.shown() == 2);
    }

    TEST_CASE("the cards: Enter opens the focused card, the arrows move the focus, three to a row") {
        launcher_run run({});
        run.frames(5);
        CHECK(run.shown() == std::nullopt);
        run.press(SDL_SCANCODE_RETURN);         // the first card has the focus
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        // Down: effect 4; Right: 5; Up: 2; Left: 1; Down twice: 4, 7; Right: 8.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_LEFT,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        CHECK(run.shown() == 8);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    TEST_CASE("Escape from an effect focuses the card of the effect shown last") {
        SUBCASE("after Tab: Enter opens the effect Tab showed") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_RETURN);     // effect 1
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);        // effect 4
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            REQUIRE(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 4);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RIGHT);      // from effect 4's card: effect 5
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 5);
        }
        SUBCASE("opened from the command line: its card has the focus on the way back") {
            launcher_run run({"30"});
            run.frames(5);
            run.press(SDL_SCANCODE_BACKSPACE);  // effect 29
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 29);
        }
    }

    // The cards' rows are 150 units high, 158 apart, from y 44; the group shows y 40 to 372.
    TEST_CASE("a click opens the card it hits; End scrolls to the last row") {
        SUBCASE("unscrolled: the first row's middle card, then the second row's first") {
            launcher_run run({});
            run.frames(5);
            run.click(320, 100);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 2);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.click(100, 300);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 4);
        }
        SUBCASE("End: the same click hits the last row's first card") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(100, 300);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            const auto cards = static_cast <int>(demoscene::all().size());
            CHECK(run.shown() == (cards - 1) / 3 * 3 + 1);  // three cards a row
        }
    }

    TEST_CASE("arguments that name no effect show the cards") {
        for (const std::vector <std::string>& arguments :
             {std::vector <std::string>{"99"}, std::vector <std::string>{"plasma"},
              std::vector <std::string>{"5", "6"}}) {
            CAPTURE(arguments.front());
            launcher_run run(arguments);
            run.frames(5);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards were on top: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}

namespace {
    using demoscene::text_cell;
    using demoscene::text_mode;
    using demoscene::text_mode_canvas;

    /// The colour of DAC entry @p i as the BIOS loads it: one of the EGA's 64.
    [[nodiscard]] neutrino::color ega(int i) {
        const auto channel = [i](int high, int low) {
            return static_cast <std::uint8_t>(((i >> high) & 1) * 42 + ((i >> low) & 1) * 21);
        };
        return neutrino::from_vga6(channel(2, 5), channel(1, 4), channel(0, 3));
    }

    /// Whether @p a and @p b are the same colour.
    [[nodiscard]] bool same(const neutrino::color& a, const neutrino::color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    /// Whether the pixel at (@p x, @p y) of @p screen, as last scanned out, is @p c.
    [[nodiscard]] bool shows(const text_mode_canvas& screen, int x, int y, const neutrino::color& c) {
        return same(screen.get_pixel(x, y), c);
    }

    constexpr std::uint8_t full_block = 0xDB;
}

TEST_SUITE("demoscene::text_mode_canvas") {
    TEST_CASE("a cell shows its glyph from the ROM font, in its attribute's colours") {
        launcher_run run({});                   // the fonts need the application
        for (const text_mode mode : {text_mode::vga_80x25, text_mode::vga_80x50}) {
            CAPTURE(static_cast <int>(mode));
            text_mode_canvas screen = text_mode_canvas::create(mode);
            const int height = screen.glyph_height();
            CHECK(screen.rows() * height == text_mode_canvas::scanlines);
            const std::vector <std::uint8_t> rom = demoscene::rom_font(mode);
            REQUIRE(rom.size() == static_cast <std::size_t>(256 * height));
            const std::span <const std::uint8_t> a = screen.glyph('A');
            CHECK(std::equal(a.begin(), a.end(), rom.begin() + 'A' * height));
            CHECK(std::any_of(a.begin(), a.end(), [](std::uint8_t row) { return row != 0; }));
            // Yellow on blue: attribute colours 14 and 1, DAC entries 62 and 1.
            screen.write(2, 1, "A", 0x1E);
            screen.scan_out();
            int lit = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < 8; ++x) {
                    const bool on = (a[static_cast <std::size_t>(y)] << x) & 0x80;
                    CHECK(shows(screen, 16 + x, height + y, on ? ega(62) : ega(1)));
                    lit += on ? 1 : 0;
                }
            }
            CHECK(lit > 0);
            CHECK(shows(screen, 0, 0, ega(0)));    // a grey space: black
        }
    }

    TEST_CASE("the ROM fonts are the IBM BIOS's, the leftmost pixel in bit 7, a glyph for every byte") {
        launcher_run run({});
        const std::vector <std::uint8_t> cga = demoscene::rom_font(text_mode::vga_80x50);
        const std::vector <std::uint8_t> vga = demoscene::rom_font(text_mode::vga_80x25);
        const auto glyph_of = [](const std::vector <std::uint8_t>& font, int height, int c) {
            const auto first = font.begin() + c * height;
            return std::vector <std::uint8_t>(first, first + height);
        };
        using bytes = std::vector <std::uint8_t>;
        CHECK(glyph_of(cga, 8, 'A') == bytes{0x30, 0x78, 0xCC, 0xCC, 0xFC, 0xCC, 0xCC, 0x00});
        CHECK(glyph_of(cga, 8, 0x01) == bytes{0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E});
        CHECK(glyph_of(cga, 8, 0x80) == bytes{0x78, 0xCC, 0xC0, 0xCC, 0x78, 0x18, 0x0C, 0x78});
        CHECK(glyph_of(cga, 8, 0xB0) == bytes{0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88});
        CHECK(glyph_of(vga, 16, 'A') == bytes{0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE,
                                              0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0x80) == bytes{0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0,
                                               0xC2, 0x66, 0x3C, 0x0C, 0x06, 0x7C, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0xDD) == bytes(16, 0xF0));    // the left half block
        // Every byte but the blank ones (NUL, space, non-breaking space) draws something.
        for (int c = 1; c < 255; ++c) {
            if (c == ' ') {
                continue;
            }
            CAPTURE(c);
            for (const auto& [font, height] : {std::pair{&cga, 8}, std::pair{&vga, 16}}) {
                const bytes g = glyph_of(*font, height, c);
                CHECK(std::any_of(g.begin(), g.end(), [](std::uint8_t row) { return row != 0; }));
            }
        }
    }

    TEST_CASE("UTF-8 becomes CP437, '?' for what it lacks and for each broken sequence") {
        CHECK(demoscene::to_cp437("A \u2588\u2580\u2584\u00e9\u263a") == std::string("A \xDB\xDF\xDC\x82\x01"));
        CHECK(demoscene::to_cp437("\u20ac") == "?");
        CHECK(demoscene::to_cp437("\x80" "A") == "?A");             // a stray continuation byte
        CHECK(demoscene::to_cp437("\x80\x80") == "??");
        CHECK(demoscene::to_cp437("\xC1\xBF") == "??");             // never a lead: an overlong 0x7F
        CHECK(demoscene::to_cp437("\xC3" "A") == "?A");             // a sequence cut short
        CHECK(demoscene::to_cp437("\xE2\x96" "A\xE2\x96") == "?A?");
        CHECK(demoscene::to_cp437("\xC0\xFF" "A") == "??A");        // bytes no sequence starts with
    }

    TEST_CASE("the start address picks the memory row the screen starts at") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.set_start_address(3 * text_mode_canvas::columns);
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));
        CHECK(shows(screen, 0, 3 * 16, ega(0)));
    }

    TEST_CASE("the start address is taken once a frame: set during the scan-out, it shows from the next") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.cell(0, 9) = text_cell{full_block, 0x0F};
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.set_start_address(3 * text_mode_canvas::columns);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 0, 3 * 16, ega(63)));      // rows 3 and 9 where they are: address 0 all frame
        CHECK(shows(screen, 0, 0, ega(0)));
        CHECK(shows(screen, 0, 9 * 16, ega(63)));      // below scanline 100 too
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));           // the new start address
        CHECK(shows(screen, 0, 6 * 16, ega(63)));
    }

    TEST_CASE("a hook that removes itself runs to its end; none runs after it") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});
        std::vector <int> called;
        // What the hook keeps lives on the heap with it: read after it removed itself.
        const std::vector <std::uint8_t> red = {255, 0, 0};
        screen.on_horizontal_retrace([&called, red](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.on_horizontal_retrace({});
            }
            s.set_dac_color(59, neutrino::color(red[0], red[1], red[2]));
            called.push_back(scanline);
        });
        screen.scan_out();
        REQUIRE(called.size() == 101);
        CHECK(called.back() == 100);
        CHECK(shows(screen, 0, 399, neutrino::color(255, 0, 0)));
        called.clear();
        screen.scan_out();
        CHECK(called.empty());
    }

    TEST_CASE("pel panning moves the screen left, the pixels coming in from the next cell of memory") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.cell(0, 1) = text_cell{full_block, 0x0F};    // the cell after row 0's last
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, 4, 0, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));
        CHECK(shows(screen, 12, 0, ega(63)));
        CHECK(shows(screen, 13, 0, ega(0)));
        CHECK(shows(screen, 636, 0, ega(0)));
        CHECK(shows(screen, 637, 0, ega(63)));
        CHECK(shows(screen, 639, 0, ega(63)));
    }

    TEST_CASE("after the line compare scanline the screen starts over from address 0, to the frame's end") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        // A diagonal: glyph row r lights pixel r mod 8, so a scanline tells which row it shows.
        std::array <std::uint8_t, 16> diagonal{};
        for (std::size_t r = 0; r < diagonal.size(); ++r) {
            diagonal[r] = static_cast <std::uint8_t>(0x80u >> (r % 8));
        }
        screen.set_glyph(1, diagonal);
        screen.cell(0, 0) = text_cell{1, 0x0F};              // shown below the split
        screen.cell(0, 4) = text_cell{full_block, 0x0F};     // the split's fifth row
        screen.cell(1, 5) = text_cell{full_block, 0x0E};     // the top's first row
        screen.cell(0, 17) = text_cell{full_block, 0x0E};    // the top's row 12, cut by the split
        screen.set_start_address(5 * text_mode_canvas::columns);
        screen.set_line_compare(195);                         // the split from 196: row 12, glyph row 4
        screen.set_pel_panning(2);
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.set_cursor_visible(false);                     // it would light address 0's rows 13-14
        // Raising the line compare once the split has begun does not end it.
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 250) {
                s.set_line_compare(1023);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 6, 0, ega(62)));      // panned by 2
        CHECK(shows(screen, 5, 0, ega(0)));
        CHECK(shows(screen, 13, 0, ega(62)));
        CHECK(shows(screen, 14, 0, ega(0)));
        CHECK(shows(screen, 0, 195, ega(62)));    // the line compare scanline is still the top's
        for (int r = 0; r < 16; ++r) {            // address 0 from its glyph's first row, not panned
            for (int x = 0; x < 16; ++x) {
                CAPTURE(r);
                CAPTURE(x);
                CHECK(shows(screen, x, 196 + r, x == r % 8 ? ega(63) : ega(0)));
            }
        }
        CHECK(shows(screen, 0, 196 + 4 * 16, ega(63)));   // past scanline 250, still the split
        CHECK(shows(screen, 7, 196 + 5 * 16 - 1, ega(63)));
        CHECK(shows(screen, 0, 196 + 5 * 16, ega(0)));
    }

    TEST_CASE("the split screen pans with the rest unless the pixel panning mode keeps it still") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.set_line_compare(199);
        screen.set_pel_panning(3);
        screen.scan_out();                        // as the BIOS leaves it: the whole screen pans
        CHECK(shows(screen, 4, 200, ega(0)));
        CHECK(shows(screen, 5, 200, ega(63)));
        CHECK(shows(screen, 12, 200, ega(63)));
        CHECK(shows(screen, 13, 200, ega(0)));
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.scan_out();
        CHECK(shows(screen, 7, 200, ega(0)));
        CHECK(shows(screen, 8, 200, ega(63)));
        CHECK(shows(screen, 15, 200, ega(63)));
        CHECK(shows(screen, 16, 200, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));      // the top still pans
    }

    TEST_CASE("horizontal blanking run past the line's end blanks the next line's first columns, black") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_dac_color(0, neutrino::color(200, 0, 0));    // the border: not what blanking shows
        screen.set_columns_shown(79);
        screen.scan_out();                        // the BIOS's 34 ends it in the same line
        CHECK(shows(screen, 0, 0, ega(63)));
        const auto blanked = [&screen](int value) {
            screen.set_end_horizontal_blanking(value);
            screen.scan_out();
            int columns = 0;
            while (columns < 80 && shows(screen, columns * 8, 399, neutrino::color(0, 0, 0))) {
                ++columns;
            }
            return columns;
        };
        CHECK(blanked(2) == 2);
        CHECK(shows(screen, 15, 0, neutrino::color(0, 0, 0)));
        CHECK(shows(screen, 16, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(blanked(0) == 0);
        CHECK(blanked(16) == 16);
        CHECK(blanked(17) == 0);
        CHECK(blanked(35) == 0);
        CHECK(blanked(36) == 36);
        CHECK(blanked(63) == 63);
        screen.set_pel_panning(5);                // blanking is timing, not memory: panning keeps it
        CHECK(blanked(2) == 2);
    }

    TEST_CASE("the cursor lights its rows of the cell at its location in the foreground, blinking") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(10, 2) = text_cell{' ', 0x1E};           // yellow on blue
        screen.set_cursor_location(2 * text_mode_canvas::columns + 10);
        const int x = 10 * 8;
        const int y = 2 * 16;
        const auto lit_rows = [&] {
            screen.scan_out();
            std::vector <int> rows;
            for (int r = 0; r < 16; ++r) {
                if (shows(screen, x, y + r, ega(62))) {
                    CHECK(shows(screen, x + 7, y + r, ega(62)));
                    rows.push_back(r);
                } else {
                    CHECK(shows(screen, x, y + r, ega(1)));
                }
            }
            return rows;
        };
        CHECK(lit_rows() == std::vector <int>{13, 14});       // the mode's underline
        CHECK(shows(screen, x - 1, y + 13, ega(0)));
        CHECK(shows(screen, x + 8, y + 13, ega(0)));
        for (int i = 0; i < 8; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());                            // hidden for 8 retraces
        for (int i = 0; i < 7; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());
        screen.vertical_retrace();
        CHECK(lit_rows() == std::vector <int>{13, 14});       // shown for the next 8
        screen.set_cursor_start(0);
        screen.set_cursor_end(15);
        CHECK(lit_rows().size() == 16);
        screen.set_cursor_start(9);
        screen.set_cursor_end(8);
        CHECK(lit_rows().empty());                            // start past end: none
        screen.set_cursor_start(4);
        screen.set_cursor_visible(false);
        CHECK(lit_rows().empty());
        screen.set_cursor_visible(true);
        CHECK(lit_rows() == std::vector <int>{4, 5, 6, 7, 8});
        // It moves with its cell's pixels.
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, x - 4, y + 4, ega(0)));          // the cells beside it: grey on black
        CHECK(shows(screen, x - 3, y + 4, ega(62)));
        CHECK(shows(screen, x + 4, y + 4, ega(62)));
        CHECK(shows(screen, x + 5, y + 4, ega(0)));
        text_mode_canvas fifty = text_mode_canvas::create(text_mode::vga_80x50);
        fifty.scan_out();
        CHECK(shows(fifty, 0, 5, ega(0)));
        CHECK(shows(fifty, 0, 6, ega(7)));                    // grey: a fresh cell's foreground
        CHECK(shows(fifty, 7, 7, ega(7)));
        CHECK(shows(fifty, 8, 6, ega(0)));
    }

    TEST_CASE("past the columns shown is border, the colour of DAC entry 0") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_columns_shown(79);
        screen.set_dac_color(0, neutrino::color(200, 0, 0));
        screen.scan_out();
        CHECK(shows(screen, 631, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(shows(screen, 639, 399, neutrino::color(200, 0, 0)));
    }

    TEST_CASE("what the horizontal retrace hook sets shows from its scanline on") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});          // light cyan: DAC entry 59
        const neutrino::color red(255, 0, 0);
        std::vector <int> called;
        screen.on_horizontal_retrace([&](text_mode_canvas& s, int scanline) {
            called.push_back(scanline);
            s.set_dac_color(59, scanline < 100 ? ega(59) : red);
        });
        screen.scan_out();
        CHECK(called.size() == 400);
        CHECK(called.front() == 0);
        CHECK(called.back() == 399);
        CHECK(shows(screen, 0, 99, ega(59)));
        CHECK(shows(screen, 0, 100, red));
        screen.on_horizontal_retrace({});
        screen.set_dac_color(59, ega(59));
        screen.scan_out();
        CHECK(shows(screen, 0, 100, ega(59)));
    }

    TEST_CASE("a redefined character shows its new rows; the rest of its glyph is blank") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        const std::array <std::uint8_t, 2> rows = {0x00, 0x07};
        screen.set_glyph(128, rows);
        screen.cell(0, 0) = text_cell{128, 0x0F};
        screen.scan_out();
        CHECK(shows(screen, 4, 1, ega(0)));
        CHECK(shows(screen, 5, 1, ega(63)));
        CHECK(shows(screen, 7, 1, ega(63)));
        CHECK(shows(screen, 7, 0, ega(0)));
        CHECK(shows(screen, 0, 2, ega(0)));       // the ROM's Ç lights these
        CHECK(shows(screen, 1, 2, ega(0)));
        CHECK(shows(screen, 1, 0, ega(0)));
        const std::array <std::uint8_t, 9> too_many{};
        CHECK_THROWS_AS(screen.set_glyph(129, too_many), std::out_of_range);
    }

    TEST_CASE("a register, cell or pixel out of range throws") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        CHECK_THROWS_AS(screen.set_pel_panning(8), std::out_of_range);
        CHECK_THROWS_AS(screen.set_pel_panning(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_columns_shown(81), std::out_of_range);
        CHECK_THROWS_AS(screen.set_start_address(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(1024), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(64), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_location(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_start(32), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_end(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_attribute_palette(16, 0), std::out_of_range);
        CHECK_THROWS_AS(screen.set_dac_color(256, neutrino::color(0, 0, 0)), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(80, 0), std::out_of_range);
        // 16384 cells: row 204 ends at column 63.
        CHECK_NOTHROW((void) screen.cell(63, 204));
        CHECK_THROWS_AS((void) screen.cell(64, 204), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(0, 205), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_dac_color(256), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_dac_color(-1), std::out_of_range);
        CHECK_NOTHROW(screen.set_line_compare(1023));
        // Off the screen is transparent black, as on a canvas.
        screen.scan_out();
        CHECK(same(screen.get_pixel(640, 0), neutrino::color(0, 0, 0, 0)));
        CHECK(same(screen.get_pixel(0, -1), neutrino::color(0, 0, 0, 0)));
        // Text written on the last row stops where memory does.
        screen.write(0, 204, std::string(80, 'x'), 0x07);
        CHECK(screen.cell(63, 204).character == 'x');
        CHECK(screen.cell(0, 0).character == ' ');
    }

    TEST_CASE("the DAC and attribute palette start as the BIOS loads them") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        for (int i = 0; i < 64; ++i) {
            CAPTURE(i);
            CHECK(same(screen.get_dac_color(i), ega(i)));
        }
        CHECK(same(screen.get_dac_color(64), neutrino::color(0, 0, 0)));
        screen.set_dac_color(200, neutrino::color(1, 2, 3));
        CHECK(same(screen.get_dac_color(200), neutrino::color(1, 2, 3)));
        // Attribute colour 6 is brown: DAC entry 20; 8 to 15 are entries 56 to 63.
        screen.clear(text_cell{full_block, 0x06});
        screen.cell(0, 0) = text_cell{full_block, 0x08};
        screen.scan_out();
        CHECK(shows(screen, 8, 0, ega(20)));
        CHECK(shows(screen, 0, 0, ega(56)));
        screen.set_attribute_palette(6, 200);
        screen.scan_out();
        CHECK(shows(screen, 8, 0, neutrino::color(1, 2, 3)));
    }
}

namespace {

// A variant that tells what is done to it, for variants_effect.
struct probe_log {
    int alive = 0;
    int most_alive = 0;
    std::vector <std::string> calls;
};
probe_log g_probes;

constexpr std::array <std::string_view, 3> probe_formulas = {"f0", "f1", "f2"};
constexpr std::array <std::string_view, 3> probe_descriptions = {"d0", "d1", "d2"};

class probe_effect final : public demoscene::effect_base {
public:
    explicit probe_effect(int id) : m_id(id) {
        ++g_probes.alive;
        g_probes.most_alive = std::max(g_probes.most_alive, g_probes.alive);
        g_probes.calls.push_back("make " + std::to_string(m_id));
    }
    ~probe_effect() override {
        --g_probes.alive;
        g_probes.calls.push_back("destroy " + std::to_string(m_id));
    }
    probe_effect(const probe_effect&) = delete;
    probe_effect& operator=(const probe_effect&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        g_probes.calls.push_back("update " + std::to_string(m_id) + " " + std::to_string(dt.count()) +
                                 (in.pressed(neutrino::key::space) || in.held(neutrino::key::space) ||
                                          in.released(neutrino::key::space) ? " space" : "") +
                                 (in.pressed(neutrino::key::c) ? " c" : ""));
    }
    void render(const neutrino::rect& viewport) override {
        g_probes.calls.push_back("render " + std::to_string(m_id) + " " + std::to_string(viewport.w));
    }
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return probe_formulas[static_cast <std::size_t>(m_id)];
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return probe_descriptions[static_cast <std::size_t>(m_id)];
    }

private:
    int m_id;
};

template <int Id>
std::unique_ptr <demoscene::effect_base> make_probe() {
    return std::make_unique <probe_effect>(Id);
}

std::unique_ptr <demoscene::effect_base> make_failing() {
    throw std::runtime_error("no such variant");
}

std::unique_ptr <demoscene::effect_base> make_nothing() {
    return nullptr;
}

void press_on(demoscene::effect_base& effect, neutrino::key k) {
    neutrino::input_snapshot in;
    in.set_key(k, neutrino::button_state{.pressed = true, .released = false, .held = true});
    effect.update(neutrino::sim_duration(0.5f), in);
}

} // namespace

TEST_SUITE("demoscene::variants_effect") {
    TEST_CASE("it shows the first variant and passes update, render, formula and description to it") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 0"});
        variants.update(neutrino::sim_duration(0.25f), neutrino::input_snapshot{});
        variants.render(neutrino::rect{0, 0, 640, 400});
        CHECK(g_probes.calls == std::vector <std::string>{"make 0", "update 0 0.250000", "render 0 640"});
        CHECK(variants.math_formula() == "f0");
        CHECK(variants.description() == "d0");
        press_on(variants, neutrino::key::c);   // another key is the variant's
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls.back() == "update 0 0.500000 c");
    }

    TEST_CASE("Space shows the next variant, around the end; the one left goes before the next is made") {
        g_probes = {};
        {
            demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 1);
            CHECK(g_probes.calls == std::vector <std::string>{"make 0", "destroy 0", "make 1", "update 1 0.500000"});
            variants.render(neutrino::rect{0, 0, 320, 200});
            CHECK(g_probes.calls.back() == "render 1 320");
            CHECK(variants.math_formula() == "f1");
            CHECK(variants.description() == "d1");
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 2);
            CHECK(variants.math_formula() == "f2");
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 0);
            CHECK(variants.description() == "d0");
            CHECK(g_probes.alive == 1);
        }
        CHECK(g_probes.alive == 0);
        CHECK(g_probes.most_alive == 1);
    }

    TEST_CASE("one variant: Space makes it again") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <1>});
        press_on(variants, neutrino::key::space);
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 1", "destroy 1", "make 1", "update 1 0.500000"});
    }

    TEST_CASE("a variant never sees Space, held, pressed or let go: it is the card's") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>});
        for (const neutrino::button_state space : {neutrino::button_state{.held = true},
                                                   neutrino::button_state{.released = true}}) {
            neutrino::input_snapshot in;
            in.set_key(neutrino::key::space, space);
            variants.update(neutrino::sim_duration(0.5f), in);
            CHECK(variants.shown() == 0);
            CHECK(g_probes.calls.back() == "update 0 0.500000");
        }
    }

    TEST_CASE("what a maker throws passes through") {
        demoscene::variants_effect variants({make_probe <0>, make_failing});
        CHECK_THROWS_AS(press_on(variants, neutrino::key::space), std::runtime_error);
    }

    TEST_CASE("no variants, an empty maker, or a maker that makes no effect is an error") {
        CHECK_THROWS_AS(demoscene::variants_effect({}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_probe <0>, nullptr}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_nothing}), std::logic_error);
        demoscene::variants_effect variants({make_probe <0>, make_nothing});
        CHECK_THROWS_AS(press_on(variants, neutrino::key::space), std::logic_error);
    }
}

namespace {

// A scroller that tells what its base does with it.
class probe_scroller final : public demoscene::retrace_scroller {
public:
    probe_scroller() { start(); }

    using retrace_scroller::new_screen;
    using retrace_scroller::next_char;
    using retrace_scroller::screen;
    using retrace_scroller::shift_left;

    std::vector <std::string> log;

    [[nodiscard]] std::ptrdiff_t retraces() const { return std::count(log.begin(), log.end(), "retrace"); }

private:
    void start() override {
        new_screen(text_mode::vga_80x25);
        log.emplace_back("start");
    }
    void retrace() override { log.emplace_back("retrace"); }
    void keys(const neutrino::input_snapshot& in) override {
        log.emplace_back(in.pressed(neutrino::key::c) ? "keys c" : "keys");
    }
};

void step(demoscene::effect_base& effect, float seconds, std::optional <neutrino::key> k = {}) {
    neutrino::input_snapshot in;
    if (k) {
        in.set_key(*k, neutrino::button_state{.pressed = true, .released = false, .held = true});
    }
    effect.update(neutrino::sim_duration(seconds), in);
}

} // namespace

TEST_SUITE("demoscene::retrace_scroller") {
    TEST_CASE("70 retraces a second, the fraction kept for the next frame; a long frame catches up 8 at most") {
        launcher_run run({});                   // the screen needs the fonts
        probe_scroller scroller;
        step(scroller, 0.1f);                   // 0.1 s: 7 retraces exactly
        CHECK(scroller.retraces() == 7);
        step(scroller, 0.05f);                  // 3.5: 3, and half a retrace owed
        CHECK(scroller.retraces() == 10);
        step(scroller, 0.05f);                  // 4
        CHECK(scroller.retraces() == 14);
        step(scroller, 1.0f);                   // 70 owed: 8
        CHECK(scroller.retraces() == 22);
        step(scroller, 0.0f);                   // the rest is not owed later
        CHECK(scroller.retraces() == 22);
    }

    TEST_CASE("R starts the scroller again; then its keys; then the frame's retraces") {
        launcher_run run({});
        probe_scroller scroller;
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::r);
        const std::vector <std::string> retraces(7, "retrace");
        std::vector <std::string> expected{"start", "keys"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::c);
        expected = {"keys c"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
    }

    TEST_CASE("each retrace is a vertical retrace of the screen: the cursor blinks 8 on, 8 off") {
        launcher_run run({});
        probe_scroller scroller;                // 80x25: the cursor on rows 13-14 of cell 0, light grey
        const auto cursor_lit = [&scroller] {
            scroller.screen().scan_out();
            return shows(scroller.screen(), 0, 13, ega(7));
        };
        CHECK(cursor_lit());
        step(scroller, 0.1f);                   // 7 retraces: on
        CHECK(cursor_lit());
        step(scroller, 0.05f);                  // 10: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 14: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 17: on
        CHECK(cursor_lit());
    }

    TEST_CASE("next_char goes around the text; a new screen reads it from its start") {
        launcher_run run({});
        probe_scroller scroller;
        std::string read;
        for (int i = 0; i < 5; ++i) {
            read += static_cast <char>(scroller.next_char("abc"));
        }
        CHECK(read == "abcab");
        scroller.new_screen(text_mode::vga_80x50);
        CHECK(scroller.next_char("abc") == 'a');
    }

    TEST_CASE("shift_left moves one row's cells left; its last cells keep theirs") {
        launcher_run run({});
        probe_scroller scroller;
        text_mode_canvas& screen = scroller.screen();
        for (int row = 2; row <= 4; ++row) {
            for (int column = 0; column < text_mode_canvas::columns; ++column) {
                screen.cell(column, row).character = static_cast <std::uint8_t>(column);
            }
        }
        scroller.shift_left(3, 2);
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            CAPTURE(column);
            CHECK(screen.cell(column, 3).character == (column < 78 ? column + 2 : column));
            CHECK(screen.cell(column, 2).character == column);
            CHECK(screen.cell(column, 4).character == column);
        }
    }
}

TEST_SUITE("demoscene::text-mode scrollers") {
    TEST_CASE("Space cycles nine scrollers in their programs' order; C switches TheDraw's raster bars, T SCROLL's") {
        launcher_run run({});                   // the screen needs the fonts
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 48;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> scrollers = (*card)->make_effect();
        const auto press = [&scrollers](neutrino::key k) {
            step(*scrollers, 1.0f / 60.0f, k);
        };
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        const auto note = [&](std::string_view program) {
            CHECK(scrollers->description().starts_with(program));
            check_glyphs(hud, scrollers->math_formula());
            check_glyphs(hud, scrollers->description());
            formulas.emplace(scrollers->math_formula());
            descriptions.emplace(scrollers->description());
        };
        const std::string thedraw(scrollers->math_formula());
        note("SCR_TXT2:");
        press(neutrino::key::c);                // raster bars
        note("TXTSCR2:");
        const std::string raster(scrollers->math_formula());
        press(neutrino::key::r);                // a restart keeps them
        CHECK(scrollers->math_formula() == raster);
        press(neutrino::key::space);
        note("SCR_HUGE:");
        press(neutrino::key::space);
        note("SCR_SMTH:");
        press(neutrino::key::space);
        note("SCR_TXT1:");
        press(neutrino::key::space);
        note("SCROLL:");
        press(neutrino::key::t);                // a cell a retrace
        note("SCROLL2:");
        press(neutrino::key::t);
        note("SCROLL:");
        press(neutrino::key::space);
        note("BIGSCROL:");
        press(neutrino::key::space);
        note("CHARTEST:");
        press(neutrino::key::space);
        note("SMTSCR:");
        press(neutrino::key::space);
        note("SCRBUMP:");
        CHECK(formulas.size() == 10);
        CHECK(descriptions.size() == 11);
        press(neutrino::key::space);            // TheDraw made again: no raster bars
        CHECK(scrollers->math_formula() == thedraw);
    }

    TEST_CASE("TheDraw's raster bars replace its light cyan, and stay on through R") {
        launcher_run run({"48"});
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        const neutrino::color light_cyan = neutrino::from_vga6(21, 63, 63);
        struct band {
            int light_cyan = 0;                 // pixels of DAC entry 59 as the BIOS sets it
            int raster = 0;                     // pixels of a raster colour: red and blue only
        };
        // The letters' rows 1-5 of 80x50, scanlines 8 to 47, as the window shows them.
        const auto look = [&light_cyan] {
            band b;
            const neutrino::image shot = neutrino::screenshot();
            const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            const auto px = rgb->pixels();
            for (std::size_t y = rgb->height() * 8 / 400; y < rgb->height() * 48 / 400; ++y) {
                for (std::size_t x = 0; x < rgb->width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb->pitch() + 3u * x];
                    if (p[0] == light_cyan.r && p[1] == light_cyan.g && p[2] == light_cyan.b) {
                        ++b.light_cyan;
                    } else if (p[1] == 0 && (p[0] != 0 || p[2] != 0)) {
                        ++b.raster;
                    }
                }
            }
            return b;
        };
        // Frames until the letters come in.
        const auto letters = [&] {
            for (int i = 0; i < 600; ++i) {
                run.frames(1);
                const band b = look();
                if (b.light_cyan > 0 || b.raster > 0) {
                    return b;
                }
            }
            FAIL("no letters");
            return band{};
        };
        band b = letters();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_R);              // a blank band, the letters coming in again
        b = letters();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
    }

    TEST_CASE("Space shows each scroller in turn; C and R work in theirs") {
        launcher_run run({"48"});
        run.frames(10);
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_C);              // TheDraw: raster bars on, then off
        run.frames(5);
        run.press(SDL_SCANCODE_C);
        for (int i = 0; i < 5; ++i) {
            run.press(SDL_SCANCODE_SPACE);
            run.frames(i == 0 ? 40 : 10);       // SCR_HUGE: a whole character in
            run.press(SDL_SCANCODE_R);
            run.frames(5);
            CHECK(run.running());
            CHECK(run.shown() == 48);
        }
    }
}

TEST_SUITE("demoscene::stretchers") {
    TEST_CASE("B switches the copper backdrop of STRSCR and its harmonic twin; Space comes round to them fresh") {
        launcher_run run({"40"});
        run.frames(5);
        REQUIRE(run.shown() == 40);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        const auto pixels = [] {
            const neutrino::image shot = neutrino::screenshot();
            auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            return std::move(*rgb);
        };
        // The status line's text pixels, palette entry 255: which stretcher it names.
        const auto status_line = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            std::vector <bool> text;
            for (std::size_t y = rgb.height() * 188 / 200; y < rgb.height(); ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb.pitch() + 3u * x];
                    text.push_back(p[0] == 255 && p[1] == 240 && p[2] == 160);
                }
            }
            return text;
        };
        // The top left pixel: a copper bar, or black without the backdrop.
        const auto backdrop_shown = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            return px[0] != 0 || px[1] != 0 || px[2] != 0;
        };
        // STRSCR, EFFECT4, the harmonic STRSCR, EFFECT2, STRETCH, SCR_UP, and STRSCR again
        const bool copper[] = {true, false, true, false, false, false, true};
        std::vector <std::vector <bool>> status;
        for (int i = 0; i < 7; ++i) {
            CAPTURE(i);
            if (i > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            CHECK(run.shown() == 40);
            if (!copper[i]) {
                run.press(SDL_SCANCODE_B);
                run.frames(3);
                CHECK(run.running());
                continue;
            }
            status.push_back(status_line());     // a fresh stretcher's: its name, the default values
            CHECK(backdrop_shown());
            run.press(SDL_SCANCODE_B);
            CHECK_FALSE(backdrop_shown());
            run.press(SDL_SCANCODE_W);
            run.press(SDL_SCANCODE_UP);
            run.press(SDL_SCANCODE_RIGHT);
            run.frames(3);
            CHECK(run.running());
            CHECK(run.shown() == 40);
        }
        REQUIRE(status.size() == 3);
        CHECK(status[0] != status[1]);          // STRSCR, harmonic
        CHECK(status[2] == status[0]);          // around to STRSCR
    }
}

namespace {

/// Pascal's round: halves away from zero.
int pascal_round(double v) {
    return static_cast <int>(v < 0 ? -std::floor(-v + 0.5) : std::floor(v + 0.5));
}

/// A table plasma made to look at: its retraces counted, its tables and memory in reach.
class probe_plasma final : public demoscene::table_plasma {
public:
    explicit probe_plasma(int row_scanlines) : table_plasma(row_scanlines) {}

    using table_plasma::memory;
    using table_plasma::set_dac;
    using table_plasma::stab1;
    using table_plasma::stab2;
    int retraces = 0;

private:
    void retrace() override { ++retraces; }
};

/// Bas van Gaalen's table plasmas, written again from his Pascal and assembler.
struct plasma_program {
    int row_scanlines;                  // the CRTC's maximum scan line, plus one
    int first_column, last_column, first_row, last_row;
    std::uint8_t i1, j1;                // at the start
    int j1_step;
    bool blue_rising;                   // the first ramp's blue x, not x / 2
    bool assembler;                     // PLASMA2's: S2[j] for the row, the bytes wrap at 256
};

/// The program's video memory after @p k retraces: 80 cells a row, the rows the 400 scanlines show.
std::vector <std::uint8_t> plasma_memory(const plasma_program& p, int k) {
    const auto table = [](bool cosine) {
        std::array <int, 256> t{};
        for (int x = 0; x < 256; ++x) {
            const double v = 128.0 * (cosine ? std::cos(2.0 * std::numbers::pi * x / 255.0)
                                             : std::sin(2.0 * std::numbers::pi * x / 255.0));
            t[static_cast <std::size_t>(x)] = (pascal_round(v) + 128) & 0xff;
        }
        return t;
    };
    static const std::array <int, 256> s1 = table(false);
    static const std::array <int, 256> s2 = table(true);
    const auto at = [](const std::array <int, 256>& t, int i) { return t[static_cast <std::size_t>(i)]; };
    const int rows = (400 + p.row_scanlines - 1) / p.row_scanlines;
    std::vector <std::uint8_t> memory(static_cast <std::size_t>(80 * rows), 0);
    const int i1 = (p.i1 - k) & 0xff;
    const int j1 = (p.j1 + p.j1_step * k) & 0xff;
    for (int y = p.first_row; y <= p.last_row; ++y) {
        const int i2 = p.assembler ? at(s1, (y + i1) & 0xff) : at(s1, (y + i1) % 255);
        const int j2 = p.assembler ? at(s2, j1) : at(s1, j1 % 255);
        for (int x = p.first_column; x <= p.last_column; ++x) {
            const int c = p.assembler ? (at(s1, (x + i2) & 0xff) + at(s2, (y + j2) & 0xff)) & 0xff
                                      : ((at(s1, (x + i2) % 255) + at(s2, (y + j2) % 255)) & 0xff) % 255;
            memory[static_cast <std::size_t>(y * 80 + x)] = static_cast <std::uint8_t>(c);
        }
    }
    return memory;
}

/// The program's DAC entry @p c.
neutrino::color plasma_color(const plasma_program& p, int c) {
    if (c == 255) {
        return neutrino::from_vga6(0, 0, 0);    // the BIOS's, which no program sets
    }
    // Ramps up and down: 0-63 and 127-64 the first, 127-190 and 254-191 the second
    const bool second = c >= 127;
    const int x = second ? (c <= 190 ? c - 127 : 254 - c) : (c <= 63 ? c : 127 - c);
    const auto v = [](int n) { return static_cast <std::uint8_t>(n); };
    return second ? neutrino::from_vga6(v(x), v(x / 4), v(x / 2))
                  : neutrino::from_vga6(v(x / 4), v(x / 2), v(p.blue_rising ? x : x / 2));
}

} // namespace

TEST_SUITE("demoscene::plasmas") {
    TEST_CASE("Space cycles Bas's five plasmas, Gardhage's, Turpeau's and the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvases need the application
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 5;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> plasmas = (*card)->make_effect();
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        for (const std::string_view program : {"PLASMA1:", "PLASMA:", "PLASMA2:", "PLASMA3:", "PLASMAT:",
                                               "plasma2.cpp:", "plasma:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(plasmas->description().starts_with(program));
            check_glyphs(hud, plasmas->math_formula());
            check_glyphs(hud, plasmas->description());
            formulas.emplace(plasmas->math_formula());
            descriptions.emplace(plasmas->description());
            step(*plasmas, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 8);
        CHECK(descriptions.size() == 8);
        CHECK(plasmas->description().starts_with("PLASMA1:"));
    }

    TEST_CASE("the tables are Bas's as Pascal stores them: what rounds to 256 wraps to 0") {
        CHECK(probe_plasma::stab1[0] == 128);
        CHECK(probe_plasma::stab1[32] == 219);
        CHECK(probe_plasma::stab1[60] == 255);
        for (const std::size_t x : {61u, 64u, 67u, 191u}) {
            CAPTURE(x);
            CHECK(probe_plasma::stab1[x] == 0);
        }
        CHECK(probe_plasma::stab1[68] == 255);
        CHECK(probe_plasma::stab1[128] == 126);
        CHECK(probe_plasma::stab1[255] == 128);
        for (const std::size_t x : {0u, 3u, 128u, 252u, 255u}) {
            CAPTURE(x);
            CHECK(probe_plasma::stab2[x] == 0);
        }
        CHECK(probe_plasma::stab2[64] == 127);
        CHECK(probe_plasma::stab2[200] == 155);
    }

    TEST_CASE("70 retraces a second, a long frame catching up 8 at most; memory is the rows 400 scanlines show") {
        launcher_run run({});                   // the canvas needs the application
        probe_plasma plasma(7);
        step(plasma, 0.1f);
        CHECK(plasma.retraces == 7);
        step(plasma, 1.0f);
        CHECK(plasma.retraces == 15);
        plasma.memory(79, 57) = 1;              // 57 rows of 7 scanlines, and the one the last shows
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(0, 58)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(80, 0)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(-1, 0)), std::out_of_range);
        CHECK_THROWS_AS(static_cast <void>(plasma.memory(0, -1)), std::out_of_range);
        probe_plasma tall(2);
        tall.memory(79, 199) = 1;
        CHECK_THROWS_AS(static_cast <void>(tall.memory(0, 200)), std::out_of_range);
    }

    TEST_CASE("each table plasma shows its program's cells, palette and window, as at one of its retraces") {
        const std::array <plasma_program, 3> programs{{
            {7, 0, 79, 0, 56, 50, 90, 2, true, false},      // PLASMA1
            {5, 5, 74, 20, 50, 50, 90, 1, false, false},    // PLASMA
            {2, 5, 74, 25, 174, 0, 90, 1, false, true},     // PLASMA2
        }};
        launcher_run run({"5"});
        REQUIRE(run.shown() == 5);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (std::size_t n = 0; n < programs.size(); ++n) {
            CAPTURE(n);
            const plasma_program& p = programs[n];
            if (n > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            const neutrino::image shot = neutrino::screenshot();
            const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            const auto px = rgb->pixels();
            // The middle of each cell, four pixels wide; the last row's one scanline if cut off
            const int rows = (400 + p.row_scanlines - 1) / p.row_scanlines;
            const auto shown = [&](int x, int y) {
                const int line = std::min(y * p.row_scanlines + p.row_scanlines / 2, 399);
                const std::size_t sx = static_cast <std::size_t>(x * 4 + 2) * rgb->width() / 320;
                const std::size_t sy = (static_cast <std::size_t>(line) * 2 + 1) * rgb->height() / 800;
                const std::uint8_t* c = &px[sy * rgb->pitch() + 3u * sx];
                return neutrino::color{c[0], c[1], c[2], 255};
            };
            // The retrace pair (i, j) comes round every 256 retraces
            std::optional <int> found;
            for (int k = 0; k < 256 && !found; ++k) {
                const std::vector <std::uint8_t> memory = plasma_memory(p, k);
                bool same = true;
                for (int y = 0; y < rows && same; ++y) {
                    for (int x = 0; x < 80 && same; ++x) {
                        const neutrino::color want = plasma_color(p, memory[static_cast <std::size_t>(y * 80 + x)]);
                        const neutrino::color got = shown(x, y);
                        same = want.r == got.r && want.g == got.g && want.b == got.b;
                    }
                }
                if (same) {
                    found = k;
                }
            }
            CHECK(found.has_value());
            // Each cell is one colour, four pixels by its rows' scanlines
            std::size_t mixed = 0;
            for (std::size_t y = 0; y < rgb->height(); ++y) {
                const std::size_t line = y * 400 / rgb->height();
                const std::size_t cell_top = line / static_cast <std::size_t>(p.row_scanlines) *
                                             static_cast <std::size_t>(p.row_scanlines) * rgb->height() / 400;
                for (std::size_t x = 0; x < rgb->width(); ++x) {
                    const std::size_t cell_left = x * 80 / rgb->width() * rgb->width() / 80;
                    const std::uint8_t* here = &px[y * rgb->pitch() + 3u * x];
                    const std::uint8_t* corner = &px[cell_top * rgb->pitch() + 3u * cell_left];
                    if (std::memcmp(here, corner, 3) != 0) {
                        ++mixed;
                    }
                }
            }
            CHECK(mixed == 0);
        }
    }
}

namespace {

/// COPPER5's DAC entry 0 for each of the 400 scanlines after @p k retraces, written again from
/// Bas van Gaalen's Pascal.
std::vector <neutrino::color> copper5_scanlines(int k) {
    constexpr int size = 350;
    std::array <int, 256> stab{};
    for (int i = 0; i < 256; ++i) {
        const double v = 105.0 * std::sin(2.0 * std::numbers::pi * i / 255.0);
        stab[static_cast <std::size_t>(i)] = pascal_round(v) + 112;
    }
    std::vector <int> pal(3 * size, 0);
    std::array <int, 3> bartab{0, 25, 50};
    pal[3 * size - 6] = pal[3 * size - 5] = pal[3 * size - 4] = 50;
    pal[3] = pal[4] = pal[5] = 50;
    for (int frame = 0; frame < k; ++frame) {
        std::fill(pal.begin() + 6, pal.begin() + 6 + 3 * size - 13, 0);
        for (std::size_t n = 0; n < 3; ++n) {
            const int line = stab[static_cast <std::size_t>(bartab[n])];
            const auto top = static_cast <std::size_t>(static_cast <int>(n % 3) + 3 * line);
            for (std::size_t i = 0; i < 64; ++i) {
                pal[top + 3 * i] = static_cast <int>(i);
                pal[top + 3 * 64 + 3 * i] = 63 - static_cast <int>(i);
            }
            bartab[n] = 1 + bartab[n] % 255;
        }
    }
    std::vector <neutrino::color> out;
    for (int scanline = 0; scanline < 400; ++scanline) {
        // A line's blue reaches the DAC in the horizontal retrace after it
        const int line = scanline == 0 || scanline > size ? size - 1 : scanline - 1;
        const auto c = [&pal, line](int channel) {
            return static_cast <std::uint8_t>(pal[static_cast <std::size_t>(3 * line + channel)]);
        };
        out.push_back(neutrino::from_vga6(c(0), c(1), c(2)));
    }
    return out;
}

/// The colours down the middle column of the window, a scanline of 400 each.
std::vector <neutrino::color> middle_column() {
    const neutrino::image shot = neutrino::screenshot();
    const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
    REQUIRE(rgb);
    std::vector <neutrino::color> out;
    for (std::size_t scanline = 0; scanline < 400; ++scanline) {
        const std::size_t y = (scanline * 2 + 1) * rgb->height() / 800;
        const std::uint8_t* c = &rgb->pixels()[y * rgb->pitch() + 3u * (rgb->width() / 2)];
        out.push_back(neutrino::color{c[0], c[1], c[2], 255});
    }
    return out;
}

} // namespace

TEST_SUITE("demoscene::coppers") {
    TEST_CASE("Space cycles Bas's coppers and the gallery's own, each with its formula and description") {
        launcher_run run({});                   // the screens need the application
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 9;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> coppers = (*card)->make_effect();
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        for (const std::string_view program : {"COPPER5:", "COPPER:", "COPPER4:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(coppers->description().starts_with(program));
            check_glyphs(hud, coppers->math_formula());
            check_glyphs(hud, coppers->description());
            formulas.emplace(coppers->math_formula());
            descriptions.emplace(coppers->description());
            step(*coppers, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 4);
        CHECK(descriptions.size() == 4);
        CHECK(coppers->description().starts_with("COPPER5:"));
    }

    TEST_CASE("COPPER5 sets DAC entry 0 on each scanline as the program does at one of its retraces") {
        launcher_run run({"9"});
        REQUIRE(run.shown() == 9);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        run.frames(3);
        const std::vector <neutrino::color> shown = middle_column();
        const auto same = [](const neutrino::color& a, const neutrino::color& b) {
            return a.r == b.r && a.g == b.g && a.b == b.b;
        };
        // The bars come round every 255 retraces
        std::optional <int> found;
        for (int k = 1; k <= 255 && !found; ++k) {
            const std::vector <neutrino::color> want = copper5_scanlines(k);
            if (std::equal(want.begin(), want.end(), shown.begin(), same)) {
                found = k;
            }
        }
        CHECK(found.has_value());
        // The grey lines above and below the bars, on scanlines 2 and 349
        const neutrino::color grey = neutrino::from_vga6(50, 50, 50);
        CHECK(same(shown[2], grey));
        CHECK(same(shown[349], grey));
    }

    TEST_CASE("P, not Space, changes the gallery's own palette: Space is the card's") {
        launcher_run run({"9"});
        REQUIRE(run.shown() == 9);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 3; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // to the gallery's own
        }
        // The metallic copper theme has no blue bars; the neon theme that P shows has
        const auto blue = [] {
            const neutrino::image shot = neutrino::screenshot();
            const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            std::size_t n = 0;
            for (std::size_t y = 0; y < rgb->height(); ++y) {
                for (std::size_t x = 0; x < rgb->width(); ++x) {
                    const std::uint8_t* c = &rgb->pixels()[y * rgb->pitch() + 3u * x];
                    n += c[2] > c[0] + 60 && c[2] > 100;
                }
            }
            return n;
        };
        run.frames(3);
        CHECK(blue() == 0);
        run.press(SDL_SCANCODE_P);
        run.frames(3);
        CHECK(blue() > 0);
        CHECK(run.shown() == 9);
    }
}

namespace {

/// Mode 13h's video memory, a byte a pixel, 320 to a row.
using mode13h_memory = std::vector <std::uint8_t>;

/// SPIRAL, written again from Bas van Gaalen's Pascal: what one retrace of the program does.
class spiral_program {
public:
    spiral_program() : m_font(demoscene::rom_font(demoscene::text_mode::vga_80x50)) {
        for (int i = 0; i <= 320; ++i) {
            const double a = i * 5.0 * std::numbers::pi / 320.0;
            m_sin[static_cast <std::size_t>(i)] = pascal_round(std::sin(a) * 22) + 22;
            m_col[static_cast <std::size_t>(i)] = std::cos(a) <= 1e-9 ? 3 : 11;    // 0 at the quarter periods
        }
    }
    void retrace(mode13h_memory& mem) {
        constexpr std::string_view txt = "HOWDY FOLKS, THIS SEEMS TO WORK...         ";
        std::rotate(m_chr.begin(), m_chr.begin() + 1, m_chr.end());
        m_chr[320] = m_font[8 * static_cast <std::size_t>(txt[m_pos - 1]) + m_row];
        for (std::size_t j = 1; j <= 312; ++j) {
            for (std::size_t k = 0; k < 8; ++k) {
                mem[static_cast <std::size_t>(146 + m_sin[j]) * 320 + j + k] =
                    (m_chr[j] & (128u >> k)) ? m_col[j] : std::uint8_t{0};
            }
        }
        if (++m_row == 8) {
            m_row = 0;
            m_pos = m_pos + 1 == txt.size() ? 1 : m_pos + 1;
        }
    }

private:
    std::vector <std::uint8_t> m_font;
    std::array <int, 321> m_sin{};
    std::array <std::uint8_t, 321> m_col{};
    std::array <std::uint8_t, 321> m_chr{};
    std::size_t m_pos = 1;
    std::size_t m_row = 0;
};

/// SCR_SPRL, written again from Bas van Gaalen's Pascal: what one retrace of the program does.
class scr_sprl_program {
public:
    scr_sprl_program() : m_font(demoscene::rom_font(demoscene::text_mode::vga_80x50)) {
        for (int i = 0; i < 256; ++i) {
            const double a = i * 4.0 * std::numbers::pi / 255.0;
            m_stab[static_cast <std::size_t>(i)] = pascal_round(std::sin(a) * 20) + 50;
            m_ctab[static_cast <std::size_t>(i)] = std::cos(a) > 0 ? 11 : 3;
        }
    }
    void retrace(mode13h_memory& mem) {
        constexpr std::string_view txt = " Howdy folks, this is a scroll like in the Amiga days...   ";
        if (m_line == 0) {
            m_ch = m_idx == 0 ? txt.size() : static_cast <unsigned char>(txt[m_idx - 1]);   // txt[0]: its length
            m_idx = 1 + m_idx % txt.size();
        }
        std::rotate(m_bitmap.begin(), m_bitmap.begin() + 1, m_bitmap.end());
        m_bitmap[319] = m_font[m_ch * 8 + m_line];
        const auto at = [this](std::size_t x) { return (x + m_j) % 255; };
        for (std::size_t x = 0; x <= 311; ++x) {
            for (std::size_t i = 0; i < 8; ++i) {
                mem[static_cast <std::size_t>(m_stab[at(x)]) * 320 + x + i] = 0;
            }
        }
        m_j = (m_j + 255) % 256;
        for (std::size_t x = 0; x <= 311; ++x) {
            for (std::size_t i = 0; i < 8; ++i) {
                mem[static_cast <std::size_t>(m_stab[at(x)]) * 320 + x + i] =
                    ((m_bitmap[x] << i) & 128) ? m_ctab[at(x)] : std::uint8_t{0};
            }
        }
        m_line = (m_line + 1) % 8;
    }

private:
    std::vector <std::uint8_t> m_font;
    std::array <int, 256> m_stab{};
    std::array <std::uint8_t, 256> m_ctab{};
    std::array <std::uint8_t, 320> m_bitmap{};
    std::size_t m_idx = 0;
    std::size_t m_j = 0;
    std::size_t m_ch = 0;
    std::size_t m_line = 0;
};

/// The window's picture at mode 13h's 320x200: a pixel's colour from the middle of its block.
std::vector <neutrino::color> mode13h_shot() {
    const neutrino::image shot = neutrino::screenshot();
    const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
    REQUIRE(rgb);
    std::vector <neutrino::color> out;
    for (std::size_t y = 0; y < 200; ++y) {
        for (std::size_t x = 0; x < 320; ++x) {
            const std::size_t sy = (2 * y + 1) * rgb->height() / 400;
            const std::size_t sx = (2 * x + 1) * rgb->width() / 640;
            const std::uint8_t* c = &rgb->pixels()[sy * rgb->pitch() + 3u * sx];
            out.push_back(neutrino::color{c[0], c[1], c[2], 255});
        }
    }
    return out;
}

/// The retraces after which @p program's memory shows as @p shown, in the BIOS's palette; none
/// within @p most.
template <typename Program>
std::optional <int> retraces_shown(const std::vector <neutrino::color>& shown, int most) {
    Program program;
    mode13h_memory mem(320 * 200, 0);
    const neutrino::color colours[] = {neutrino::from_vga6(0, 0, 0), neutrino::from_vga6(0, 42, 42),
                                       neutrino::from_vga6(21, 63, 63)};
    const auto colour = [&colours](std::uint8_t index) { return colours[index == 0 ? 0 : index == 3 ? 1 : 2]; };
    for (int k = 1; k <= most; ++k) {
        program.retrace(mem);
        bool same = true;
        for (std::size_t i = 0; i < mem.size() && same; ++i) {
            const neutrino::color want = colour(mem[i]);
            same = want.r == shown[i].r && want.g == shown[i].g && want.b == shown[i].b;
        }
        if (same) {
            return k;
        }
    }
    return std::nullopt;
}

} // namespace

TEST_SUITE("demoscene::spirals") {
    TEST_CASE("Space cycles SPIRAL, SCR_SPRL, twister2.cpp, twister and the gallery's own, each with its texts") {
        launcher_run run({});                   // the fonts need the application
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 19;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> spirals = (*card)->make_effect();
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        for (const std::string_view program : {"SPIRAL:", "SCR_SPRL:", "twister2.cpp:", "twister:",
                                               "The gallery's own"}) {
            CAPTURE(program);
            CHECK(spirals->description().starts_with(program));
            check_glyphs(hud, spirals->math_formula());
            check_glyphs(hud, spirals->description());
            formulas.emplace(spirals->math_formula());
            descriptions.emplace(spirals->description());
            step(*spirals, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 5);
        CHECK(descriptions.size() == 5);
        CHECK(spirals->description().starts_with("SPIRAL:"));
    }

    TEST_CASE("SPIRAL and SCR_SPRL draw what their programs draw, as at one of their retraces") {
        launcher_run run({"19"});
        REQUIRE(run.shown() == 19);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // The text comes in. The launcher runs at most 5 steps of 1/120 s a frame, so 92 frames are
        // at most 268 retraces: the searches below reach far past them.
        run.frames(90);
        const std::optional <int> spiral = retraces_shown <spiral_program>(mode13h_shot(), 1000);
        CHECK(spiral.has_value());
        run.press(SDL_SCANCODE_SPACE);
        run.frames(90);
        const std::optional <int> scr_sprl = retraces_shown <scr_sprl_program>(mode13h_shot(), 1000);
        CHECK(scr_sprl.has_value());
        // Late enough for the text to show: more than the 8 retraces a glyph takes to come in
        CHECK(spiral.value_or(0) > 40);
        CHECK(scr_sprl.value_or(0) > 40);
    }

    TEST_CASE("M, not Space, changes the gallery's own mode: Space is the card's") {
        launcher_run run({"19"});
        REQUIRE(run.shown() == 19);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 4; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The twisting column leaves the screen's left and right sixths black; the polar spiral does not
        const auto lit_at_sides = [] {
            const std::vector <neutrino::color> shot = mode13h_shot();
            std::size_t n = 0;
            for (std::size_t y = 0; y < 200; ++y) {
                for (std::size_t x = 0; x < 320; ++x) {
                    const neutrino::color& c = shot[y * 320 + x];
                    n += (x < 53 || x >= 267) && c.r + c.g + c.b > 96;
                }
            }
            return n;
        };
        run.frames(3);
        CHECK(lit_at_sides() == 0);
        run.press(SDL_SCANCODE_M);
        run.frames(3);
        CHECK(lit_at_sides() > 1000);
        CHECK(run.shown() == 19);
    }
}

namespace {

/// A RETRO program made to look at: its frames counted and their times added up, each finding
/// the framebuffer cleared, or as the last frame left it where @p kept.
class probe_retro final : public demoscene::retro_program {
public:
    explicit probe_retro(bool kept = false)
        : retro_program(kept ? before_frame::keep : before_frame::clear) {}

    int frames = 0;
    double first = -1;                      ///< the first frame's time
    double time = 0;
    bool cleared = true;

private:
    void frame(double deltatime) override {
        const auto fb = framebuffer();
        cleared = cleared && fb.front() == 0 && fb.back() == 0;
        fb.front() = 7;
        fb.back() = 7;
        if (frames++ == 0) {
            first = deltatime;
        }
        time += deltatime;
    }
};

/// A RETRO program that lights its framebuffer's first and last pixels white.
class corners_retro final : public demoscene::retro_program {
private:
    void frame(double) override {
        set_color(1, 255, 255, 255);
        framebuffer().front() = 1;
        framebuffer().back() = 1;
    }
};

/// The RETRO screen's 320x240 pixels as the window shows them, at 4:3 in its middle.
std::vector <neutrino::color> retro_shot() {
    const neutrino::image shot = neutrino::screenshot();
    const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
    REQUIRE(rgb);
    const std::size_t w = rgb->height() * 4 / 3;
    const std::size_t left = (rgb->width() - w) / 2;
    std::vector <neutrino::color> out;
    for (std::size_t y = 0; y < 240; ++y) {
        for (std::size_t x = 0; x < 320; ++x) {
            const std::size_t sy = (2 * y + 1) * rgb->height() / 480;
            const std::size_t sx = left + (2 * x + 1) * w / 640;
            const std::uint8_t* c = &rgb->pixels()[sy * rgb->pitch() + 3u * sx];
            out.push_back(neutrino::color{c[0], c[1], c[2], 255});
        }
    }
    return out;
}

bool same_rgb(const neutrino::color& a, const neutrino::color& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

/// metaballs.cpp, written again from Johan Gardhage's source: whether pixel (x, y) is white in
/// the frame drawn after @p moves moves.
class metaballs_program {
public:
    metaballs_program() {
        for (ball& b : m_balls) {
            b.x = static_cast <float>(m_random.below(320));
            b.y = static_cast <float>(m_random.below(240));
            b.vx = m_random.below(2.0f);
            b.vy = m_random.below(2.0f);
            b.r = static_cast <float>(m_random.below(10) + 10);
        }
    }
    [[nodiscard]] bool white(int x, int y) const {
        float sum = 0;
        for (const ball& b : m_balls) {
            const float a = static_cast <float>(x) - b.x;
            const float c = static_cast <float>(y) - b.y;
            sum += 50 * b.r / std::sqrt(a * a + c * c);
        }
        return sum >= 50;
    }
    void move() {
        for (ball& b : m_balls) {
            b.vx = b.x < 0 || b.x > 320 ? -b.vx : b.vx;
            b.vy = b.y < 0 || b.y > 240 ? -b.vy : b.vy;
            b.x += b.vx;
            b.y += b.vy;
        }
    }

private:
    struct ball {
        float x, y, vx, vy, r;
    };
    demoscene::retro_random m_random;
    std::array <ball, 5> m_balls{};
};

/// blobs.cpp, written again from Johan Gardhage's source: its screen after each frame.
class blobs_program {
public:
    blobs_program() {
        for (int y = 0; y < 40; ++y) {
            for (int x = 0; x < 40; ++x) {
                const auto d = static_cast <float>((y - 20) * (y - 20) + (x - 20) * (x - 20));
                const float f = d / 400;
                const double base = 0.7 - static_cast <double>(f * f);
                // pow of a negative number is NaN, which x86 casts to 0
                m_blob[static_cast <std::size_t>(y * 40 + x)] =
                    d <= 400 && base >= 0 ? static_cast <int>(std::pow(base, 3.3) * 255.0) : 0;
            }
        }
        m_pos.fill({140, 100});
    }
    const std::vector <int>& frame() {
        for (auto& p : m_pos) {
            p[0] += m_random.below(5) - 2;
            p[1] += m_random.below(5) - 2;
        }
        std::fill(m_screen.begin(), m_screen.end(), 0);
        for (auto& p : m_pos) {
            if (p[0] > 0 && p[0] < 280 && p[1] > 0 && p[1] < 200) {
                for (int y = 0; y < 40; ++y) {
                    for (int x = 0; x < 40; ++x) {
                        int& c = m_screen[static_cast <std::size_t>((p[1] + y) * 320 + p[0] + x)];
                        c = std::min(c + m_blob[static_cast <std::size_t>(y * 40 + x)], 255);
                    }
                }
            } else {
                p = {140, 100};
            }
        }
        return m_screen;
    }

private:
    demoscene::retro_random m_random;
    std::array <int, 1600> m_blob{};
    std::array <std::array <int, 2>, 160> m_pos{};
    std::vector <int> m_screen = std::vector <int>(320 * 240, 0);
};

} // namespace

TEST_SUITE("demoscene::metaballs") {
    TEST_CASE("the RETRO library's random numbers: glibc's rand(), here from seed 1; RAND, its fraction of the max") {
        demoscene::retro_random random;
        for (const int want : {1804289383, 846930886, 1681692777, 1714636915, 1957747793, 424238335, 719885386,
                               1649760492, 596516649, 1189641421}) {
            CHECK(random.rand() == want);
        }
        demoscene::retro_random fives;
        for (const int want : {4, 1, 3, 3, 4, 0, 1, 3, 1, 2, 2, 3}) {
            CHECK(fives.below(5) == want);
        }
        demoscene::retro_random unit;
        CHECK(unit.unit() == doctest::Approx(1804289383.0 / 2147483647.0).epsilon(1e-6));
#ifdef __GLIBC__
        demoscene::retro_random ours;
        std::srand(1);
        bool same = true;
        for (int i = 0; i < 100000 && same; ++i) {
            same = ours.rand() == std::rand();
        }
        CHECK(same);
#endif
    }

    TEST_CASE("a 60 Hz display's retraces: 6 in a tenth of a second") {
        demoscene::retrace_clock clock(60);
        CHECK(clock.advance(neutrino::sim_duration(0.1f)) == 6);
        CHECK(clock.advance(neutrino::sim_duration(1.0f)) == 8);
    }

    TEST_CASE("a RETRO program draws 60 frames a second, told 0 s then 1/60 s, its screen cleared before each") {
        launcher_run run({});                   // the screen needs the application
        probe_retro program;
        step(program, 0.1f);
        CHECK(program.frames == 6);
        step(program, 1.0f);
        CHECK(program.frames == 14);
        CHECK(program.first == 0.0);
        CHECK(program.time == doctest::Approx(13.0 / 60.0));
        CHECK(program.cleared);
        probe_retro kept(true);                 // a DEMO_Render2 program: the screen as it left it
        step(kept, 0.1f);
        CHECK(kept.frames == 6);
        CHECK_FALSE(kept.cleared);
    }

    TEST_CASE("Space cycles Gardhage's three metaballs, Turpeau's and the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvases need the application
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 23;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> balls = (*card)->make_effect();
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        for (const std::string_view program : {"metaballs.cpp:", "blobs.cpp:", "metaballs2.cpp:", "metaball:",
                                               "The gallery's own"}) {
            CAPTURE(program);
            CHECK(balls->description().starts_with(program));
            check_glyphs(hud, balls->math_formula());
            check_glyphs(hud, balls->description());
            formulas.emplace(balls->math_formula());
            descriptions.emplace(balls->description());
            step(*balls, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 5);
        CHECK(descriptions.size() == 5);
        CHECK(balls->description().starts_with("metaballs.cpp:"));
    }

    TEST_CASE("metaballs.cpp and blobs.cpp draw what their programs draw, as at one of their frames, at 4:3") {
        launcher_run run({"23"});
        REQUIRE(run.shown() == 23);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // At most 5 steps of 1/120 s a frame: 32 frames are at most 80 of the program's frames,
        // far inside the searches below
        run.frames(30);
        // metaballs.cpp: sample pixels until a frame matches them, then every pixel
        {
            const std::vector <neutrino::color> shown = retro_shot();
            const neutrino::color white = neutrino::color(255, 255, 255);
            const auto lit = [&shown, &white](int x, int y) {
                return same_rgb(shown[static_cast <std::size_t>(y * 320 + x)], white);
            };
            metaballs_program program;
            std::optional <int> found;
            for (int k = 1; k <= 300 && !found; ++k) {
                bool same = true;
                for (int i = 0; i < 97 && same; ++i) {
                    const int x = i * 37 % 320;
                    const int y = i * 53 % 240;
                    same = program.white(x, y) == lit(x, y);
                }
                for (int y = 0; y < 240 && same; ++y) {
                    for (int x = 0; x < 320 && same; ++x) {
                        same = program.white(x, y) == lit(x, y) &&
                               (lit(x, y) || same_rgb(shown[static_cast <std::size_t>(y * 320 + x)], {}));
                    }
                }
                if (same) {
                    found = k;
                }
                program.move();
            }
            CHECK(found.has_value());
        }
        run.press(SDL_SCANCODE_SPACE);
        run.frames(30);
        {
            const std::vector <neutrino::color> shown = retro_shot();
            blobs_program program;
            std::optional <int> found;
            for (int k = 1; k <= 300 && !found; ++k) {
                const std::vector <int>& screen = program.frame();
                bool same = true;
                for (std::size_t i = 0; i < screen.size() && same; ++i) {
                    const int c = screen[i];
                    const neutrino::color want(static_cast <std::uint8_t>(c / 2.5), static_cast <std::uint8_t>(c / 1.5),
                                               static_cast <std::uint8_t>(c));
                    same = same_rgb(want, shown[i]);
                }
                if (same) {
                    found = k;
                }
            }
            CHECK(found.has_value());
        }
    }

    TEST_CASE("M, not Space, changes the gallery's own style: Space is the card's") {
        launcher_run run({"23"});
        REQUIRE(run.shown() == 23);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 4; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The smooth style colours the field's halo too; the solid blob only its inside
        const auto lit = [] {
            const std::vector <neutrino::color> shot = mode13h_shot();
            return static_cast <std::size_t>(std::count_if(shot.begin(), shot.end(), [](const neutrino::color& c) {
                return c.r + c.g + c.b > 60;
            }));
        };
        run.frames(3);
        const std::size_t smooth = lit();
        run.press(SDL_SCANCODE_M);
        run.frames(3);
        const std::size_t solid = lit();
        CAPTURE(smooth);
        CAPTURE(solid);
        CHECK(solid * 3 < smooth * 2);
        CHECK(run.shown() == 23);
    }
}

namespace {

/// FNV-1a over the red, green and blue of @p pixels, in order.
std::uint32_t fnv1a(const std::vector <neutrino::color>& pixels) {
    std::uint32_t h = 2166136261u;
    for (const neutrino::color& c : pixels) {
        for (const std::uint8_t b : {c.r, c.g, c.b}) {
            h = (h ^ b) * 16777619u;
        }
    }
    return h;
}

/// FNV-1a over @p bytes.
std::uint32_t fnv1a_bytes(std::span <const std::uint8_t> bytes) {
    std::uint32_t h = 2166136261u;
    for (const std::uint8_t b : bytes) {
        h = (h ^ b) * 16777619u;
    }
    return h;
}

/// A scene that runs @p draw as it enters, and leaves: painter calls need a scene current.
class drawing_scene final : public neutrino::base_scene {
public:
    explicit drawing_scene(std::function <void()> draw)
        : m_draw(std::move(draw)) {}

    void on_enter() override {
        m_draw();
        neutrino::pop_scene();
    }
    void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}
    void render() override {}

private:
    std::function <void()> m_draw;
};

/// What @p effect draws on a target texture of @p size, filling it: its pixels row by row.
std::vector <neutrino::color> drawn(launcher_run& run, demoscene::effect_base& effect, neutrino::dim size) {
    std::vector <neutrino::color> out;
    neutrino::push_scene(std::make_unique <drawing_scene>([&] {
        std::optional <neutrino::texture> target = neutrino::texture::create(size, neutrino::texture_access::target);
        if (!target) {
            return;
        }
        target->compose([&] { effect.render(neutrino::rect{0, 0, size.width, size.height}); }, neutrino::colors::black);
        const auto rgb = target->to_image().convert(neutrino::pixel_format::RGB24);
        if (!rgb) {
            return;
        }
        for (std::size_t y = 0; y < static_cast <std::size_t>(size.height); ++y) {
            for (std::size_t x = 0; x < static_cast <std::size_t>(size.width); ++x) {
                const std::uint8_t* c = &rgb->pixels()[y * rgb->pitch() + 3u * x];
                out.push_back(neutrino::color{c[0], c[1], c[2], 255});
            }
        }
    }));
    run.frames(3);
    REQUIRE(out.size() == static_cast <std::size_t>(size.width * size.height));
    return out;
}

} // namespace

TEST_SUITE("demoscene::plasmas") {
    TEST_CASE("a table plasma's DAC keeps the low 6 bits of the components the program gives it") {
        launcher_run run({});                   // the canvas needs the application
        probe_plasma plasma(7);
        plasma.memory(0, 0) = 5;
        plasma.set_dac(5, 64 + 10, 128 + 20, 255);
        const std::vector <neutrino::color> shot = drawn(run, plasma, {320, 400});
        const neutrino::color dac = neutrino::from_vga6(10, 20, 63);
        CHECK(shot[0].r == dac.r);
        CHECK(shot[0].g == dac.g);
        CHECK(shot[0].b == dac.b);
    }
}

namespace fire_card {

/// What 3D_FCUBE showed after each of its first 300 frames, its program built with Bas's units and
/// run in DOSBox: FNV-1a over the red, green and blue of its 320x200 pixels, row by row.
constexpr std::array <std::uint32_t, 300> fcube_frames{
    0xa2cad353, 0x5ace04c2, 0x3acdb619, 0x5a150573, 0xc3a3636f, 0xae5f4729, 0x86991f97, 0xdb9b3736,
    0xa350e98b, 0xceb47948, 0x350962d2, 0x1ad544db, 0x2434e79d, 0x922f611a, 0x4423f0af, 0x77888d45,
    0x8f79f5ad, 0x15fe4219, 0xef501a5e, 0x8f4a526c, 0xd20e1200, 0x73242edd, 0xb8c2947f, 0xccb28259,
    0x8272a07c, 0x65de178d, 0x3c639879, 0x27bc1835, 0xd182f791, 0x9f832a60, 0x9d3b6872, 0x70d6cb31,
    0xfc2e76ac, 0xa8d3f46a, 0xf285cabd, 0xc6d5c8e6, 0x8663dc8d, 0xa7a990a9, 0x153e2657, 0xce01e2d9,
    0x1ed58320, 0xda23e656, 0xc2b1406d, 0x00d052c4, 0xdb2602c9, 0x9851f64f, 0x10262c81, 0xd0851faf,
    0x0e8bd8f8, 0xc8ac4c66, 0x98b117b5, 0x0597a1fd, 0x5581dc28, 0xd28df960, 0x637aebe7, 0xc6f343d1,
    0xe64ccadb, 0x88891425, 0xfbd82aa3, 0xbf33dbd7, 0x76d8caed, 0x07ad2888, 0xd4e693b1, 0xb49bcc85,
    0x7eeb58de, 0x8aa318f4, 0xa110d5e7, 0xedeab7e9, 0xf0ae2e01, 0x8d0481cd, 0x6e509434, 0xca65f405,
    0x6df31286, 0x2c513c02, 0x09bde439, 0x0c345a5f, 0xff913b96, 0x0e5a62ec, 0x010a8806, 0x3a2eda33,
    0x15418800, 0x9483b642, 0x564a6b20, 0xaf78e656, 0x898a4193, 0xc4d3e4c3, 0x1345fb4b, 0x18df61fc,
    0x6101bab7, 0x2dc8f6e5, 0xf57c79a7, 0xfd719142, 0xadcd6d73, 0xd27e0d61, 0x2bc60789, 0x16910264,
    0xb9ccdbcb, 0x08b68987, 0x6c7687af, 0x113bffcb, 0x79831c04, 0xfd2ec58c, 0x7dd36b74, 0x6cd9dff4,
    0x609653e7, 0xd857abb3, 0x9892f7c1, 0xbc063bb2, 0x4888e430, 0xf205f569, 0x3bcf4d12, 0x0b49d25c,
    0x96317e59, 0x745efb33, 0xcc23ed0a, 0xe1f206ab, 0x7555fff0, 0xb46d2d60, 0x7b2d141d, 0x04888360,
    0x01b396c0, 0x1ec182db, 0x74804233, 0xf03a1bdd, 0x831071e6, 0xa41f2ecd, 0x2221e719, 0x972340e0,
    0x11b4e965, 0xa0ab7ecc, 0x19f323c9, 0x19c7a5a1, 0xd83dc81b, 0xcc812ed2, 0xe73ebf23, 0xfa5452cd,
    0x20eb7f2b, 0xe0a935df, 0xb93632b9, 0xff5fc783, 0x93bdf54b, 0xd3e19bc7, 0x0d03ef80, 0xf8f314c4,
    0xd96b8bd8, 0x90a977b6, 0xf1fef12f, 0x0e67f4cf, 0x3b3c226c, 0x9d224bae, 0x1544db01, 0x1c10c910,
    0x315d3029, 0x3e73aee6, 0x7b8e1b93, 0xbaa2defb, 0x2546236b, 0xa07b2d7d, 0xc32fc5f4, 0x102248a1,
    0xa43b7cef, 0x49c33fc1, 0x914722b9, 0x12f29141, 0x762bf964, 0x7c4cb255, 0x1af19294, 0x0ee5686f,
    0x84001e46, 0x9fa8d518, 0x5233dbee, 0xf759787f, 0x45cbe6e4, 0xd217c5ba, 0x3d2ecc5a, 0x0a559529,
    0x71d5c802, 0x8ab86679, 0x5ae9007b, 0x33d33f16, 0x606ed60d, 0x40292cd9, 0xce408099, 0x84e3e18c,
    0x82286417, 0x1d0ff6ba, 0xa4c33cfd, 0xa7fde26c, 0xb5c36395, 0x0b79183d, 0x4737be9f, 0xd489ab98,
    0xe2075d89, 0x24241292, 0x19bdf924, 0x7a9a3bc2, 0xae33a2ee, 0x3c96b7c1, 0x45e1d597, 0xa9ae8068,
    0x058408d2, 0x2b5137fd, 0x99995522, 0xf6158dad, 0x7a477c5f, 0xd0b19a7e, 0x53f0f949, 0xd23563a3,
    0x97643243, 0x256bcdef, 0xb5fd5428, 0xe4d0cee9, 0x923fc544, 0xecf2dad3, 0xaae73026, 0x62927c02,
    0xb75fe82c, 0x319dc4fe, 0x9f00a975, 0x4bd5e62d, 0x7d89ed17, 0xfd9d8d83, 0xc4f82904, 0x40c0f710,
    0x620fd806, 0x7868d329, 0x59429377, 0x4294714d, 0x9c796c26, 0x50560d91, 0x72d55ee7, 0x0c75b0ae,
    0x21082d6d, 0xe6630af5, 0x9d4a182d, 0x091b8ff9, 0x9b0b1524, 0xb5f22bfd, 0x3b7c10f0, 0x8a7c3973,
    0x8565d032, 0xb7a53dee, 0xa253fa47, 0x0bc10ab5, 0xc15a8216, 0xaba08996, 0x8bb9aa40, 0x96eaa5b1,
    0x46d98836, 0xefb57aa9, 0xa09aeff1, 0x6ff2cc59, 0xe70a13e2, 0xd4856d17, 0x1534a646, 0x13141a6e,
    0x019898df, 0x4122e509, 0x618502a4, 0x77390fd4, 0xec628b54, 0x4122b24e, 0x6021cc34, 0x659cb9d0,
    0xaa1242dd, 0x84ad1289, 0xdd8129d7, 0xb67ca7d6, 0x2e933f3f, 0x537b5e99, 0x50484967, 0x27dd7de8,
    0xd9c2c46f, 0x95fdfdb0, 0x70ba7b39, 0xbce71d9f, 0x6521c5e9, 0x45f9870a, 0xf69041bc, 0x9299e1d4,
    0x61ab7587, 0x0dc18244, 0x582c28d8, 0xc800f589, 0x1b234324, 0x374bef31, 0xd94104c1, 0xf5b90f16,
    0x4a624f1a, 0x82c592ac, 0xfc3bb111, 0x0b7166cd, 0xa333d478, 0xc6ebb67e, 0x5de8c621, 0x5b4693cf,
    0x1ec1aa4b, 0x459b25ca, 0x3ba2bbe0, 0xf106d6b4,
};

/// The frame of 3D_FCUBE the window shows, counted from 1; none of the first 300.
std::optional <int> fcube_frame_shown() {
    const std::uint32_t h = fnv1a(mode13h_shot());
    const auto at = std::find(fcube_frames.begin(), fcube_frames.end(), h);
    if (at == fcube_frames.end()) {
        return std::nullopt;
    }
    return static_cast <int>(at - fcube_frames.begin()) + 1;
}

/// What firecube.cpp showed after each of its first 300 frames, its program built with the RETRO
/// library and run with rand() from seed 1, the first frame told 0 s and the others 1/60 s:
/// FNV-1a over the red, green and blue of its 320x240 pixels, row by row.
constexpr std::array <std::uint32_t, 300> firecube_frames{
    0x97bc59ad, 0x2899cf61, 0xa8379405, 0x7f9a24fd, 0x3a5c5585, 0x14d131c9, 0xb8f75ddd, 0xcb9af58d,
    0xccc0bbd5, 0x5b2b17fd, 0x3bb68a61, 0xba2a7aad, 0x76f2365d, 0x53e7daed, 0x1c0864e5, 0x8f64bc61,
    0xc610c36d, 0x132fff6d, 0xdb9b014d, 0x5330a741, 0x5fd98961, 0xbfdee3bd, 0xf9d3eb19, 0xe658b089,
    0x5f98d751, 0x7ddae981, 0xa6e7d705, 0xfdfc98f5, 0x5c7b6fb9, 0x3194cb81, 0x8dc78315, 0x39d899a5,
    0xd74855b9, 0x91f9c351, 0xc44f33ad, 0x28d5dbb9, 0x4a9a3771, 0x1870d41d, 0x4ade7da5, 0xe76caffd,
    0x57f9c3f9, 0x6e9d513d, 0x5dfa7255, 0x6c3b9141, 0x211887ed, 0xbbaf9ae5, 0x572c49cd, 0x5ce6fd6d,
    0xaa745421, 0x0a4bce69, 0x2f370f39, 0x8f9dc1a1, 0x4bab5e3d, 0x38d1c655, 0x999e4f79, 0xd8b2225d,
    0x9504fa09, 0xce5ddc59, 0x73619891, 0xec6a7cdd, 0x8671c099, 0xbbe0e9c1, 0xffd481a1, 0xbd633365,
    0xdd3e56c1, 0xf8357361, 0x37694595, 0xb81522cd, 0xb07fa415, 0xb019c839, 0xf2e77b31, 0xca451989,
    0x7f4250b1, 0xfdfca571, 0xd8599bb1, 0xe1125c59, 0x0a0604f1, 0xe8499e91, 0xdfdafe51, 0xb6468065,
    0x0f6d6aad, 0xc8311fc5, 0xb91a2e89, 0x859c30d9, 0xa67172dd, 0x243c7d7d, 0xed7de7e5, 0x2893fbf5,
    0x6ed4c101, 0x6e55ae29, 0x5ce5a421, 0xe2e5e881, 0xb93f3f59, 0xe0cace1d, 0x1b68b2d5, 0x5e7dc76d,
    0x757afc49, 0x468be04d, 0xb48db5f1, 0x190426b5, 0xe864bf09, 0x07b726ed, 0x9b9cb325, 0xdb51fc39,
    0xc8f8fa35, 0xdf04bc6d, 0xea72bac5, 0x69d54379, 0x75bac831, 0xe4e3b579, 0x74c000a5, 0x5febea8d,
    0xb8661a71, 0xf106ed91, 0x6a124e95, 0x73a58d0d, 0x08682891, 0x79f6161d, 0x81c20dc9, 0x2e2521b9,
    0x7d5983c5, 0xf73ff54d, 0xb90d8815, 0x1323c761, 0x3c1766c5, 0x4a066291, 0x58b1092d, 0x43ac1e3d,
    0x912a266d, 0x26fdbf6d, 0x9e902b99, 0xb561c4a9, 0x22d259ad, 0x4b3c54c5, 0x389526d5, 0x41ee8f6d,
    0x4a0fa619, 0xea8f6ebd, 0x79b7e52d, 0x5a1b5631, 0xb8240889, 0x589fa53d, 0xc427319d, 0xbcf84431,
    0x6e71db51, 0x217eb099, 0xd8f2dfd9, 0x1fd48095, 0xe514ea9d, 0x113e9255, 0xeef900c5, 0xa262286d,
    0xc94db379, 0x2533be81, 0xd23f524d, 0x0542e9e1, 0xc4c2bf71, 0x48b7e075, 0xd28ed819, 0xe409ed65,
    0xebd66cad, 0x6a9ea9e9, 0xb4c34195, 0x0cda5cdd, 0xe39055e9, 0x0c113e25, 0x8e2b76fd, 0x6a9d1f51,
    0x2d472ee5, 0xf38977a5, 0xbfede68d, 0x3184941d, 0x9d7e2f8d, 0x93723d15, 0x2c665351, 0xcdb4e449,
    0x2fe8d125, 0xd80f60f1, 0x574d5e95, 0xf3080d91, 0x2c1bc4ed, 0xd8b2c899, 0x0f32d065, 0x37f639b9,
    0x2f325db5, 0xc90d4a35, 0x77698865, 0xbefcaf29, 0x03936639, 0xb498bfd5, 0xef231ffd, 0x10cb7ffd,
    0x0fc84c01, 0x0142c055, 0xac4d8829, 0x031fa585, 0x48edf199, 0x5ddc7d55, 0x5bd974b9, 0x8236b109,
    0x7127b109, 0x7ca4e359, 0xe54b5509, 0x40e7ec45, 0x92441ba1, 0x9c4bf799, 0x4e2c4389, 0x315a1271,
    0xf102b245, 0x770dce9d, 0xa4f4c4c1, 0x05055f5d, 0xebbf62bd, 0xb98c593d, 0xdb0070c9, 0x61697c71,
    0xdb4ef629, 0x6c1dd5ed, 0x1c8d2e6d, 0xb63c5fd5, 0x8eb4284d, 0x2666fb3d, 0x8b8d3205, 0x36f243dd,
    0xb8ba1575, 0xd8a788d5, 0x31b80fd9, 0xacfd4fa5, 0xb1fbba99, 0xd9083d59, 0x076c8419, 0x56fc3891,
    0x43cf1649, 0xe8336be5, 0x6675a1f1, 0x09bc76f9, 0xf69fb8ad, 0xdbd1fec9, 0xfc531af1, 0x3c88f1b5,
    0x53437ead, 0x186d0a65, 0x45b37829, 0xff5489f1, 0x23c1645d, 0xeb50bf51, 0x23aaedfd, 0x99a457cd,
    0x1d8587f9, 0x1e89df2d, 0x02a9660d, 0xa319869d, 0xb00bfd65, 0x08f74c91, 0x2d420bd9, 0x88f2c06d,
    0xcb02174d, 0x78d69161, 0xc1e0290d, 0x9e44d38d, 0xa2cceb81, 0x863f0d45, 0x16577aa5, 0x1f1155cd,
    0x1e3e8609, 0x58f0f2d9, 0xbff91d2d, 0xf19356c9, 0x5f7260a9, 0x8e6b04ed, 0x9b3c40e9, 0x0e15b795,
    0x8d451979, 0x736336ed, 0x59e793bd, 0x189a5d81, 0x5f15f3d1, 0x4480f16d, 0x6e597ee1, 0x650547d9,
    0x90a63415, 0xe8e4d9bd, 0x4bdf3449, 0x1dc3696d, 0xd84fbc75, 0x599551c9, 0xa47d1fad, 0xca33a1dd,
    0x68fd7c35, 0x768e6e11, 0xaa1937c1, 0xedc633b1, 0x3ee17a81, 0xf7a376cd, 0x60571b09, 0x414e7bd5,
    0x70a1ac69, 0xcd6d069d, 0x9c0bc5a5, 0xe772c599,
};

/// The frame of firecube.cpp the window shows, counted from 1; none of the first 300.
std::optional <int> firecube_frame_shown() {
    const std::uint32_t h = fnv1a(retro_shot());
    const auto at = std::find(firecube_frames.begin(), firecube_frames.end(), h);
    if (at == firecube_frames.end()) {
        return std::nullopt;
    }
    return static_cast <int>(at - firecube_frames.begin()) + 1;
}

/// A frame's corners and sorted faces as 3D_FCUBE had them: its x, y and z angles, the corners on
/// the screen with their depths, and the faces' depths and numbers far to near, from 0.
struct fcube_geometry {
    std::uint8_t phix, phiy, phiz;
    std::array <int, 8> xp, yp, z;
    std::array <int, 6> polyz, pind;
};

// Frames 1, 77 and 200 of the DOSBox run
constexpr std::array <fcube_geometry, 3> fcube_geometries{{
    {0, 0, 0, {178, 182, 138, 142, 178, 182, 138, 142}, {118, 122, 122, 118, 82, 78, 78, 82},
     {-20, 20, 20, -20, -20, 20, 20, -20}, {-20, 0, 0, 0, 0, 20}, {1, 3, 4, 0, 2, 5}},
    {152, 228, 104, {126, 149, 173, 150, 149, 167, 193, 172}, {100, 125, 129, 99, 75, 100, 100, 71},
     {2, -14, 16, 32, -16, -32, -2, 14}, {-15, -9, -8, 8, 9, 15}, {0, 3, 5, 1, 2, 4}},
    {142, 85, 114, {179, 145, 129, 160, 192, 160, 144, 171}, {124, 107, 109, 125, 90, 70, 79, 95},
     {15, 30, -3, -18, 3, 18, -15, -30}, {-16, -7, -6, 6, 7, 16}, {4, 1, 3, 2, 5, 0}},
}};

/// The pixels of @p screen in colour @p c, and the box they fill: x0, y0, x1, y1 inclusive.
struct painted {
    std::size_t count = 0;
    int x0 = 320, y0 = 200, x1 = -1, y1 = -1;
};

painted paint(const std::vector <std::uint8_t>& screen, std::uint8_t c) {
    painted p;
    for (int y = 0; y < 200; ++y) {
        for (int x = 0; x < 320; ++x) {
            if (screen[static_cast <std::size_t>(y * 320 + x)] == c) {
                ++p.count;
                p.x0 = std::min(p.x0, x);
                p.y0 = std::min(p.y0, y);
                p.x1 = std::max(p.x1, x);
                p.y1 = std::max(p.y1, y);
            }
        }
    }
    return p;
}

} // namespace fire_card

TEST_SUITE("demoscene::fires") {
    using namespace fire_card;

    TEST_CASE("Space cycles 3D_FCUBE, Gardhage's three fires, Turpeau's and the gallery's own, each with its texts") {
        launcher_run run({});                   // the fonts need the application
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 8;
        });
        REQUIRE(card != effects.end());
        CHECK((*card)->author == "Bas van Gaalen, Johan Gardhage & Pierre-Jean Turpeau");
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> fires = (*card)->make_effect();
        std::set <std::string> formulas;
        for (const std::string_view program : {"3D_FCUBE:", "firecube.cpp:", "firelogo.cpp:", "fire.cpp:", "fire:",
                                               "The gallery's own"}) {
            CAPTURE(program);
            CHECK(fires->description().starts_with(program));
            check_glyphs(hud, fires->math_formula());
            check_glyphs(hud, fires->description());
            formulas.emplace(fires->math_formula());
            step(*fires, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 6);
        CHECK(fires->description().starts_with("3D_FCUBE:"));
    }

    TEST_CASE("the u_3d unit's tables are its negated cosine and sine") {
        constexpr std::array <std::size_t, 8> at{0, 1, 32, 64, 96, 128, 192, 255};
        constexpr std::array <int, 8> cosines{-128, -128, -91, 0, 91, 128, 0, -128};
        constexpr std::array <int, 8> sines{0, -3, -91, -128, -91, 0, 128, 3};
        for (std::size_t i = 0; i < at.size(); ++i) {
            CAPTURE(at[i]);
            CHECK(demoscene::bas_3d::ctab()[at[i]] == cosines[i]);
            CHECK(demoscene::bas_3d::stab()[at[i]] == sines[i]);
        }
    }

    TEST_CASE("the u_3d unit turns, projects and sorts 3D_FCUBE's corners and faces as the unit did") {
        constexpr std::array <std::array <int, 3>, 8> points{{
            {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20},
            {-20, 20, -20}, {-20, 20, 20}, {20, 20, 20}, {20, 20, -20}}};
        constexpr std::array <std::array <std::size_t, 4>, 6> planes{{
            {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};
        for (const fcube_geometry& g : fcube_geometries) {
            CAPTURE(static_cast <int>(g.phix));
            std::array <int, 8> z{};
            for (std::size_t n = 0; n < points.size(); ++n) {
                CAPTURE(n);
                int x = points[n][0];
                int y = points[n][1];
                z[n] = points[n][2];
                demoscene::bas_3d::rotate(x, y, z[n], g.phix, g.phiy, g.phiz);
                int xp = 0;
                int yp = 0;
                demoscene::bas_3d::conv3dto2d(xp, yp, x, y, z[n]);
                CHECK(xp + 160 == g.xp[n]);
                CHECK(yp + 100 == g.yp[n]);
                CHECK(z[n] == g.z[n]);
            }
            std::array <int, 6> polyz{};
            std::array <int, 6> pind{};
            for (std::size_t n = 0; n < planes.size(); ++n) {
                polyz[n] = (z[planes[n][0]] + z[planes[n][1]] + z[planes[n][2]] + z[planes[n][3]]) / 4;
                pind[n] = static_cast <int>(n);
            }
            demoscene::bas_3d::quicksort(polyz, pind);
            CHECK(polyz == g.polyz);
            CHECK(pind == g.pind);
        }
        // Equal depths, in the order the unit's quicksort leaves them (run in DOSBox): the middle pivot's
        constexpr std::array <std::array <int, 6>, 3> tied{{
            {1, 1, 2, 1, 1, 2}, {2, 1, 1, 2, 1, 1}, {1, 2, 1, 1, 2, 1}}};
        constexpr std::array <std::array <int, 6>, 3> tied_order{{
            {4, 3, 0, 1, 5, 2}, {4, 5, 2, 1, 0, 3}, {3, 5, 2, 0, 4, 1}}};
        for (std::size_t t = 0; t < tied.size(); ++t) {
            CAPTURE(t);
            std::array <int, 6> polyz = tied[t];
            std::array <int, 6> pind{0, 1, 2, 3, 4, 5};
            demoscene::bas_3d::quicksort(polyz, pind);
            CHECK(pind == tied_order[t]);
        }
        int x = 0;
        int y = 0;
        demoscene::bas_3d::conv3dto2d(x, y, 5, 5, demoscene::bas_3d::dist);
        CHECK(x == -1);
        CHECK(y == -1);
    }

    TEST_CASE("u_vga's polygon fills from one left of a row's ends, rows 1 to 199 and ends 1 to 319") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        demoscene::bas_3d::polygon(screen, 10, 10, 20, 10, 20, 20, 10, 20, 0, 0, 5);
        const painted square = paint(screen, 5);
        CHECK(square.count == 11 * 12);
        CHECK(square.x0 == 9);
        CHECK(square.x1 == 20);
        CHECK(square.y0 == 10);
        CHECK(square.y1 == 20);
        demoscene::bas_3d::polygon(screen, 10, 10, 20, 10, 20, 20, 10, 20, 100, 50, 6);
        const painted moved = paint(screen, 6);
        CHECK(moved.count == 11 * 12);
        CHECK(moved.x0 == 109);
        CHECK(moved.y0 == 60);
        demoscene::bas_3d::polygon(screen, -10, -10, 5, -10, 5, 5, -10, 5, 0, 0, 7);
        const painted top_left = paint(screen, 7);
        CHECK(top_left.count == 5 * 6);         // rows 1 to 5, columns 0 to 5
        CHECK(top_left.x0 == 0);
        CHECK(top_left.y0 == 1);
        demoscene::bas_3d::polygon(screen, 310, 190, 330, 190, 330, 210, 310, 210, 0, 0, 8);
        const painted bottom_right = paint(screen, 8);
        CHECK(bottom_right.count == 10 * 11);   // rows 190 to 199, columns 309 to 319
        CHECK(bottom_right.x1 == 319);
        CHECK(bottom_right.y1 == 199);
        demoscene::bas_3d::polygon(screen, 10, 200, 20, 200, 20, 220, 10, 220, 0, 0, 9);
        demoscene::bas_3d::polygon(screen, 10, -20, 20, -20, 20, 0, 10, 0, 0, 0, 9);
        CHECK(paint(screen, 9).count == 0);     // below the screen, and on row 0 at most
        // Edges across a row set its first end only: a quadrilateral flat on one row leaves it unfilled
        demoscene::bas_3d::polygon(screen, 10, 50, 20, 50, 30, 50, 40, 50, 0, 0, 10);
        CHECK(paint(screen, 10).count == 0);
    }

    TEST_CASE("3D_FCUBE draws what its program drew, frame for frame") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // At most 5 steps of 1/120 s a frame at 70 frames a second: 62 frames are at most 181 of
        // the program's, and 92 at most 269, inside the 300 the table holds
        run.frames(60);
        const std::optional <int> first = fcube_frame_shown();
        run.frames(30);
        const std::optional <int> later = fcube_frame_shown();
        REQUIRE(first.has_value());
        REQUIRE(later.has_value());
        CAPTURE(*first);
        // Each frame runs at least 1/60 s: 70 a second are at least 70 in the 61 since the card came
        CHECK(*first >= 70);
        CHECK(*later > *first);
    }

    TEST_CASE("firecube.cpp draws what its program drew, frame for frame") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        run.press(SDL_SCANCODE_SPACE);
        // At most 5 steps of 1/120 s a frame at 60 frames a second: 92 frames are at most 230 of the
        // program's, inside the 300 the table holds
        run.frames(60);
        const std::optional <int> first = firecube_frame_shown();
        run.frames(30);
        const std::optional <int> later = firecube_frame_shown();
        REQUIRE(first.has_value());
        REQUIRE(later.has_value());
        CAPTURE(*first);
        CHECK(*first >= 59);                    // 60 a second in the 61 frames since Space
        CHECK(*later > *first);
    }

    TEST_CASE("3D_FCUBE draws a frame a retrace, 70 a second, and firecube.cpp 60, each its program's frame") {
        launcher_run run({});                   // the renderer needs the application
        const std::unique_ptr <demoscene::effect_base> fcube = demoscene::make_fired_cube();
        const std::unique_ptr <demoscene::effect_base> firecube = demoscene::make_firecube();
        for (const int second : {1, 2}) {
            CAPTURE(second);
            for (int i = 0; i < 120; ++i) {
                step(*fcube, 1.0f / 120.0f);
                step(*firecube, 1.0f / 120.0f);
            }
            CHECK(fnv1a(drawn(run, *fcube, {320, 200})) == fcube_frames[static_cast <std::size_t>(70 * second - 1)]);
            CHECK(fnv1a(drawn(run, *firecube, {320, 240})) ==
                  firecube_frames[static_cast <std::size_t>(60 * second - 1)]);
        }
    }

    TEST_CASE("a RETRO screen shows at 4:3, as large as the viewport holds, with bars at its sides or ends") {
        launcher_run run({});                   // the renderer needs the application
        corners_retro program;
        step(program, 0.1f);
        const auto lit = [](const std::vector <neutrino::color>& shot, int width, int x, int y) {
            const neutrino::color& c = shot[static_cast <std::size_t>(y * width + x)];
            return c.r != 0 || c.g != 0 || c.b != 0;
        };
        const auto row_black = [&lit](const std::vector <neutrino::color>& shot, int width, int y) {
            for (int x = 0; x < width; ++x) {
                if (lit(shot, width, x, y)) {
                    return false;
                }
            }
            return true;
        };
        // Narrower than 4:3: 240x180 in the middle, bars above and below
        const std::vector <neutrino::color> narrow = drawn(run, program, {240, 240});
        CHECK(lit(narrow, 240, 0, 30));
        CHECK(lit(narrow, 240, 239, 209));
        CHECK(row_black(narrow, 240, 29));
        CHECK(row_black(narrow, 240, 210));
        // Wider: 320x240 in the middle, bars at the sides
        const std::vector <neutrino::color> wide = drawn(run, program, {400, 240});
        CHECK(lit(wide, 400, 40, 0));
        CHECK(lit(wide, 400, 359, 239));
        CHECK_FALSE(lit(wide, 400, 39, 0));
        CHECK_FALSE(lit(wide, 400, 360, 239));
    }

    TEST_CASE("RETRO's OBJ loader reads vertices and faces of v/vt/vn corners, and skips the rest") {
        const demoscene::retro_model model = demoscene::retro_model::load(
            "o a cube\n# a comment, and a line the loader does not read\nvn 1 1 1\n"
            "v 1 2 3\nv -1.5 0.25 4\nv 0 0 -2\nv 7 8 9\n"
            "f 1/1/1 2/1/1 3/1/1 4/1/1\nf 4/1/1 3/1/1 2/1/1\nf 1/1/1 2//1 3/1/1\n");
        REQUIRE(model.vertices().size() == 4);
        CHECK(model.vertices()[1].x == -1.5f);
        CHECK(model.vertices()[1].y == 0.25f);
        CHECK(model.vertices()[3].z == 9.0f);
        REQUIRE(model.faces().size() == 3);
        CHECK(model.faces()[0].vertices == 4);
        CHECK(model.faces()[0].vertex[3] == 3);
        CHECK(model.faces()[1].vertices == 3);
        CHECK(model.faces()[1].vertex[0] == 3);
        CHECK(model.faces()[2].vertices == 1);  // a corner not v/vt/vn ends the face
        CHECK(model.faces()[0].c == 0);
    }

    TEST_CASE("RETRO's OBJ loader reads as the library's fscanf and fgets do, and throws on what it cannot use") {
        // What the library loads from this text: 3 vertices, faces [0 1] and [2 0 1 2]
        const demoscene::retro_model model = demoscene::retro_model::load(
            "f 1/ 1/ 2 2/1/1x 3/1/1\nf 3/1/1 1/1/1 2/1/1 3/1/1 1/1/1\nv +1 2 3\nv 4 5\n6\n#" +
            std::string(127, ' ') + "v 7 8 9\n#" + std::string(126, ' ') + "v 1 1 1\n");
        REQUIRE(model.vertices().size() == 3);
        CHECK(model.vertices()[0].x == 1.0f);  // a number may start with +
        CHECK(model.vertices()[1].z == 6.0f);  // a vertex's numbers may go on to the next line
        CHECK(model.vertices()[2].x == 7.0f);  // 127 characters of a line skipped, the rest read on
        REQUIRE(model.faces().size() == 2);
        CHECK(model.faces()[0].vertices == 2); // a corner's numbers may have space after a /
        CHECK(model.faces()[0].vertex[1] == 1);
        CHECK(model.faces()[1].vertices == 4); // four corners at most
        CHECK(model.faces()[1].vertex[0] == 2);
        CHECK(model.faces()[1].vertex[3] == 2);

        // What the library loads from this text: 4 vertices, faces [], [] and [0 1 2]: the numbers of
        // vt and vn lines read, not their lines skipped; a space before a / ends a face; a sign with
        // no number after it taken
        const demoscene::retro_model numbers = demoscene::retro_model::load(
            "vn\tv 1 2 3\nvt 0.5\nf 1 /2/3\nv 1 2 3\nf +v 4 5 6\nf 1/1/1 2/1/1 3/1/1\nvn 1 2 -v 7 8 9\n");
        REQUIRE(numbers.vertices().size() == 4);
        CHECK(numbers.vertices()[0].x == 1.0f);
        CHECK(numbers.vertices()[2].x == 4.0f);
        CHECK(numbers.vertices()[3].z == 9.0f);
        REQUIRE(numbers.faces().size() == 3);
        CHECK(numbers.faces()[0].vertices == 0);
        CHECK(numbers.faces()[1].vertices == 0);
        CHECK(numbers.faces()[2].vertices == 3);
        // A vt line's two numbers read, the rest of its line read on: the library loads vertex (3, 4, 5)
        const demoscene::retro_model after_vt = demoscene::retro_model::load("vt 1 2 v 3 4 5\n");
        REQUIRE(after_vt.vertices().size() == 1);
        CHECK(after_vt.vertices()[0].x == 3.0f);

        // A model with no faces draws nothing
        demoscene::retro_model bare = demoscene::retro_model::load("v 0 0 0\n");
        std::vector <std::uint8_t> screen(320 * 240, 0);
        demoscene::retro_random random;
        bare.rotate(0, 0, 0);
        bare.project();
        bare.render_fire_wireframe(screen, random);
        CHECK(std::all_of(screen.begin(), screen.end(), [](std::uint8_t c) { return c == 0; }));

        for (const std::string_view bad : {"v 1 x 3\n", "v 1 2\n", "v nan 0 0\n", "v 1e40 0 0\n", "v 1e 2 3\n",
                                           "v 1 2 3e\n", "v 1 2 0x10\n", "v 0 0 0\nf 2/1/1 1/1/1 1/1/1\n",
                                           "v 0 0 0\nf 0/1/1 1/1/1 1/1/1\n", "v 0 0 0\nf -1/1/1 1/1/1 1/1/1\n",
                                           "v 0 0 0\nf -2147483648/1/1\n", "v 0 0 0\nf 99999999999/1/1\n"}) {
            CAPTURE(bad);
            CHECK_THROWS_AS(static_cast <void>(demoscene::retro_model::load(bad)), std::invalid_argument);
        }
    }

    TEST_CASE("RETRO's 8-pixel blur clamps at the edges, and its fire line draws a random number a pixel shown") {
        // What the library's RETRO_Blur(RETRO_BLUR_8, 3) and RETRO_DrawFireLine made of these screens
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto at = [&screen](int x, int y) -> std::uint8_t& {
            return screen[static_cast <std::size_t>(y * 320 + x)];
        };
        const auto lit = [&screen] {
            std::vector <std::array <int, 3>> out;
            for (std::size_t i = 0; i < screen.size(); ++i) {
                if (screen[i] != 0) {
                    out.push_back({static_cast <int>(i % 320), static_cast <int>(i / 320), screen[i]});
                }
            }
            return out;
        };
        at(0, 0) = 80;
        at(319, 0) = 160;
        at(0, 239) = 200;
        at(319, 239) = 240;
        at(100, 238) = 96;
        demoscene::retro_gfx::blur_8(screen, 3);
        const std::vector <std::array <int, 3>> blurred{
            {0, 0, 7}, {318, 0, 17}, {319, 0, 19}, {99, 236, 9}, {100, 236, 10}, {101, 236, 10}, {102, 236, 1},
            {0, 237, 47}, {1, 237, 27}, {2, 237, 3}, {99, 237, 9}, {100, 237, 10}, {101, 237, 10}, {102, 237, 1},
            {318, 237, 27}, {319, 237, 60}, {0, 238, 97}, {1, 238, 59}, {2, 238, 4}, {99, 238, 9}, {100, 238, 1},
            {318, 238, 57}, {319, 238, 124}, {0, 239, 122}, {1, 239, 42}, {2, 239, 12}, {3, 239, 1}, {318, 239, 87},
            {319, 239, 179}};
        CHECK(lit() == blurred);

        std::fill(screen.begin(), screen.end(), std::uint8_t{0});
        demoscene::retro_random random;
        demoscene::retro_gfx::draw_fire_line(screen, -5, 10, 5, 10, 10, 50, random);
        demoscene::retro_gfx::draw_fire_line(screen, 316, 236, 324, 244, 100, 20, random);
        demoscene::retro_gfx::draw_fire_line(screen, 3, 2, 1, -4, 30, 9, random);
        const std::vector <std::array <int, 3>> lines{
            {3, 0, 33}, {3, 1, 35}, {3, 2, 34}, {0, 10, 52}, {1, 10, 29}, {2, 10, 49}, {3, 10, 49}, {4, 10, 55},
            {5, 10, 19}, {316, 236, 106}, {317, 237, 115}, {318, 238, 105}, {319, 239, 111}};
        CHECK(lit() == lines);
        CHECK(random.below(1000) == 513);       // the library's next random number: none drawn off the screen
    }

    TEST_CASE("RETRO's lines and blurs throw for a buffer shorter than the library's screen") {
        std::vector <std::uint8_t> screen(320 * 239, 0);
        demoscene::retro_random random;
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_line(screen, 0, 0, 10, 10, 1), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_fire_line(screen, 0, 0, 10, 10, 1, 2, random),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_4(screen, 3), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_8(screen, 3), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_gfx::blur_8(screen, 3, demoscene::retro_gfx::blur_edges::wrap),
                        std::invalid_argument);
        CHECK(std::all_of(screen.begin(), screen.end(), [](std::uint8_t v) { return v == 0; }));
        CHECK(random.below(1000) == demoscene::retro_random{}.below(1000));   // none drawn
        CHECK_NOTHROW(demoscene::retro_gfx::draw_line(screen, 0, 0, 10, 10, 1, 320, 239));
    }

    TEST_CASE("B, not Space, bursts the gallery's own fire: Space is the card's") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 5; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The floor's sparks leave about a fifth of the bottom two rows black; a burst fills them
        const auto black_at_floor = [] {
            const std::vector <neutrino::color> shot = mode13h_shot();
            return static_cast <std::size_t>(std::count_if(shot.begin() + 198 * 320, shot.end(),
                                                           [](const neutrino::color& c) {
                                                               return c.r + c.g + c.b < 30;
                                                           }));
        };
        run.frames(30);
        const std::size_t steady = black_at_floor();
        run.press(SDL_SCANCODE_B);
        run.frames(5);
        const std::size_t burst = black_at_floor();
        CAPTURE(steady);
        CHECK(steady > 40);
        CHECK(burst == 0);
        CHECK(run.shown() == 8);
    }
}

namespace solids_card {

/// A program of the card, and what it showed after three of its frames: FNV-1a over the red,
/// green and blue of its pixels, row by row.
struct solid_frames {
    std::string_view program;
    std::unique_ptr <demoscene::effect_base> (*make)();
    std::array <std::uint32_t, 3> frames;
};

/// Bas's programs of the card, and what each showed after its frames 1, 71 and 141, built with his
/// units and run in DOSBox.
const std::array <solid_frames, 5> solids{{
    {"3DCUBE", demoscene::make_polygoned_cube, {0x2df3a68d, 0xad2be49e, 0x537eab3b}},
    {"3DCUBESH", demoscene::make_shaded_cube, {0xbf282a4d, 0x7541d1c5, 0xff82f0fe}},
    {"3DHEXASH", demoscene::make_shaded_hexagon, {0x182d1712, 0xfb9eaecf, 0xe94569d3}},
    {"3DHOLESH", demoscene::make_holed_hexagon, {0xf28030c6, 0x769f1038, 0x9377d9c8}},
    {"3DL4A", demoscene::make_polygoned_l4a, {0x9117393d, 0xa422e550, 0x2fa69015}},
}};

/// 3D_TMAP1 on RETRO's Gouraud fill in place of u_vga's, and what it shows after its frames 1, 71
/// and 141: its corners as its program turned and projected them in DOSBox, filled by the
/// library's own RETRO_DrawGouraudPolygon.
const solid_frames gouraud_tmap1{"3D_TMAP1", demoscene::make_gouraud_shaded_cube,
                                 {0x1fc61805, 0x8aa64449, 0xb1084171}};

/// Johan Gardhage's programs of the card, and what each showed after its frames 1, 61 and 121,
/// built from his source and run from seed 1, its frames cleared as his library clears them.
const std::array <solid_frames, 5> retro_solids{{
    {"hiddenlinecube", demoscene::make_hiddenlinecube, {0xd2e487c9, 0x704ec006, 0xb2e5c904}},
    {"flatcube", demoscene::make_flatcube, {0x610004b6, 0x51a37ca7, 0x60195d90}},
    {"flatshadedcube", demoscene::make_flatshadedcube, {0x3d1aa610, 0x9e15c0ca, 0x5f07e045}},
    {"gouraudcube", demoscene::make_gouraudcube, {0xb4681adb, 0x0c8a3e06, 0xfb352229}},
    {"phongcube", demoscene::make_phongcube, {0xd4605789, 0x36fbbee1, 0xc4897e9d}},
}};

/// Checks that @p solid's port shows its frames 1, @p rate + 1 and 2·@p rate + 1 on its screen of
/// @p size, a frame a retrace at @p rate retraces a second.
void check_solid(launcher_run& run, const solid_frames& solid, int rate, neutrino::dim size) {
    CAPTURE(solid.program);
    const std::unique_ptr <demoscene::effect_base> effect = solid.make();
    step(*effect, 1.5f / static_cast <float>(rate));    // one retrace, and half the next
    CHECK(fnv1a(drawn(run, *effect, size)) == solid.frames[0]);
    for (std::size_t second = 1; second <= 2; ++second) {
        for (int i = 0; i < 120; ++i) {
            step(*effect, 1.0f / 120.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, size)) == solid.frames[second]);
    }
}

/// 3D_13H built with each of its objects, in the order M goes through them, and what each
/// showed after its frames 1, 71 and 141.
struct object_frames {
    std::string_view object;
    std::array <std::uint32_t, 3> frames;
};

const std::array <object_frames, 9> objects_13h{{
    {"deca", {0x82cb915f, 0x5c34db5a, 0x3c9bdc8f}},
    {"cube", {0x2619b26d, 0x9f7bb998, 0x2f0ae4a5}},
    {"l4a", {0x2f89294d, 0x1f313add, 0x4feb773e}},
    {"loes", {0x58a7a2a5, 0x805f1bc3, 0x18318a38}},
    {"bar", {0xf05c2413, 0x17b7cfe1, 0x2d91c42f}},
    {"tri", {0x1dc8bd3f, 0x804e892f, 0x69f14c46}},
    {"bas", {0x78a68117, 0x44686ca1, 0x72d2b38a}},
    {"check", {0x47088919, 0x2b5f72bc, 0x65ef8740}},
    {"sven", {0x12cb103c, 0x3c6dfa77, 0x549d3f8b}},
}};

/// 3D_LINE built with each of its objects, in the order M goes through them, and what each showed
/// after its frames 1, 71 and 141, read from the VGA's memory.
const std::array <object_frames, 2> objects_line{{
    {"cube", {0x31a5c465, 0x2b1c5315, 0x309db531}},
    {"deca", {0xe8f863b5, 0x88c13cb9, 0xaeced635}},
}};

/// Checks that @p make's program draws each of @p objects as the program built with it drew it,
/// pressing M before the first frame as often as the object's place.
void check_built_objects(launcher_run& run, std::unique_ptr <demoscene::effect_base> (*make)(),
                         std::span <const object_frames> objects) {
    for (std::size_t k = 0; k < objects.size(); ++k) {
        CAPTURE(objects[k].object);
        const std::unique_ptr <demoscene::effect_base> effect = make();
        for (std::size_t i = 0; i < k; ++i) {
            step(*effect, 0.0f, neutrino::key::m);
        }
        step(*effect, 1.5f / 70.0f);
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects[k].frames[0]);
        for (std::size_t second = 1; second <= 2; ++second) {
            for (int i = 0; i < 120; ++i) {
                step(*effect, 1.0f / 120.0f);
            }
            CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects[k].frames[second]);
        }
    }
}

/// The pixels of @p screen in colour @p c, as (x, y), row by row, each row left to right.
std::vector <std::pair <int, int>> pixels_of(const std::vector <std::uint8_t>& screen, std::uint8_t c) {
    std::vector <std::pair <int, int>> found;
    for (int y = 0; y < 200; ++y) {
        for (int x = 0; x < 320; ++x) {
            if (screen[static_cast <std::size_t>(y * 320 + x)] == c) {
                found.emplace_back(x, y);
            }
        }
    }
    return found;
}

/// What 3D_13H built with deca showed after its frame 211.
constexpr std::uint32_t deca_frame_211 = 0x0e180e80;

/// What 3DL4A showed after its frame 32, where the L seen edge-on reaches across the screen.
constexpr std::uint32_t l4a_frame_32 = 0x0bbe9348;

/// What 3DHEXASH showed after its frame 27, where its sixth face, which it does not draw, would
/// show past the five it does.
constexpr std::uint32_t hexash_frame_27 = 0x7325690b;

/// A program that sets DAC entry 128 from bytes past 6 bits and fills its screen with the entry.
class dac_probe final : public demoscene::mode13h_program {
public:
    dac_probe() { set_dac(128, 64, 75, 127); }

private:
    void frame() override { std::ranges::fill(virtual_screen(), std::uint8_t{128}); }
};

/// The columns of row @p y holding colour @p c, first and last, or -1 and -1 for none; they must
/// run unbroken.
std::pair <int, int> run_of(const std::vector <std::uint8_t>& screen, int y, std::uint8_t c) {
    int first = -1;
    int last = -1;
    int count = 0;
    for (int x = 0; x < 320; ++x) {
        if (screen[static_cast <std::size_t>(y * 320 + x)] == c) {
            first = first < 0 ? x : first;
            last = x;
            ++count;
        }
    }
    CHECK(count == (first < 0 ? 0 : last - first + 1));
    return {first, last};
}

/// The pixels of @p screen, 320 a row, that are not 0, as (x, y, colour), row by row.
std::vector <std::array <int, 3>> lit_of(const std::vector <std::uint8_t>& screen) {
    std::vector <std::array <int, 3>> out;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        if (screen[i] != 0) {
            out.push_back({static_cast <int>(i % 320), static_cast <int>(i / 320), screen[i]});
        }
    }
    return out;
}

} // namespace solids_card

namespace frames_card {

/// The effect card @p number makes.
std::unique_ptr <demoscene::effect_base> make_card(int number) {
    for (const demoscene::effect_info* e : demoscene::all()) {
        if (e->number == number) {
            return e->make_effect();
        }
    }
    return nullptr;
}

/// Card @p number's variant @p variant: Space pressed that many times, on no time.
std::unique_ptr <demoscene::effect_base> make_variant(int number, int variant) {
    std::unique_ptr <demoscene::effect_base> effect = make_card(number);
    REQUIRE(effect != nullptr);
    for (int i = 0; i < variant; ++i) {
        step(*effect, 0.0f, neutrino::key::space);
    }
    return effect;
}

/// A frame of a reference run, counted from 0, and FNV-1a over the red, green and blue of its
/// pixels, row by row.
struct frame_hash {
    int frame;
    std::uint32_t hash;
};

/// A key pressed for a frame, counted from 0.
struct frame_key {
    int frame;
    neutrino::key key;
};

/// Runs @p effect a frame a step at @p rate frames a second, the first step a frame and a half,
/// pressing @p keys before their frames, and checks what it draws after each of @p frames.
void check_frames(launcher_run& run, demoscene::effect_base& effect, int rate, neutrino::dim size,
                  std::vector <frame_key> keys, std::vector <frame_hash> frames) {
    int frame = 0;
    for (const frame_hash& f : frames) {
        for (; frame <= f.frame; ++frame) {
            std::optional <neutrino::key> key;
            for (const frame_key& k : keys) {
                if (k.frame == frame) {
                    key = k.key;
                }
            }
            step(effect, (frame == 0 ? 1.5f : 1.0f) / static_cast <float>(rate), key);
        }
        CAPTURE(f.frame);
        CHECK(fnv1a(drawn(run, effect, size)) == f.hash);
    }
}

/**
 * Shows each variant of card @p number in turn, Space moving to the next, and checks that each
 * one's description starts with its program in @p programs, that its formula and description
 * have glyphs in the HUD's font, that the descriptions differ, and that Space comes back round
 * to the first. Returns how many different formulas the variants show.
 */
std::size_t check_variants(int number, std::initializer_list <std::string_view> programs) {
    const neutrino::font hud = demoscene::make_hud_font();
    const std::unique_ptr <demoscene::effect_base> effect = make_card(number);
    REQUIRE(effect != nullptr);
    std::set <std::string> formulas;
    std::set <std::string> descriptions;
    for (const std::string_view program : programs) {
        CAPTURE(program);
        CHECK(effect->description().starts_with(program));
        check_glyphs(hud, effect->math_formula());
        check_glyphs(hud, effect->description());
        formulas.emplace(effect->math_formula());
        descriptions.emplace(effect->description());
        step(*effect, 1.0f / 60.0f, neutrino::key::space);
    }
    CHECK(descriptions.size() == programs.size());
    CHECK(effect->description().starts_with(*programs.begin()));
    return formulas.size();
}

/// What @p screen lights: x, y and index, row by row.
std::vector <std::array <int, 3>> lit_pixels(std::span <const std::uint8_t> screen, int width) {
    std::vector <std::array <int, 3>> lit;
    for (std::size_t i = 0; i < screen.size(); ++i) {
        if (screen[i] != 0) {
            lit.push_back({static_cast <int>(i) % width, static_cast <int>(i) / width, screen[i]});
        }
    }
    return lit;
}

} // namespace frames_card

TEST_SUITE("demoscene::shaded solids") {
    using namespace solids_card;

    TEST_CASE("Space cycles Bas's solids, then Gardhage's, each with its formula and description") {
        launcher_run run({});
        CHECK(frames_card::check_variants(49, {"3DCUBE:", "3DCUBESH:", "3DHEXASH:", "3DHOLESH:", "3DL4A:",
                                               "3D_13H, deca:", "3D_LINE, cube:", "3D_TMAP1:", "hiddenlinecube.cpp:",
                                               "flatcube.cpp:", "flatshadedcube.cpp:", "gouraudcube.cpp:",
                                               "phongcube.cpp:"}) == 13);
    }

    TEST_CASE("each of Bas's solids draws what its program drew, a frame a retrace") {
        launcher_run run({});                   // the renderer needs the application
        for (const solid_frames& solid : solids) {
            check_solid(run, solid, 70, {320, 200});
        }
    }

    TEST_CASE("3D_TMAP1 draws its program's cube with RETRO's Gouraud fill, a frame a retrace") {
        launcher_run run({});
        check_solid(run, gouraud_tmap1, 70, {320, 200});
    }

    TEST_CASE("each of Gardhage's solids draws what his program drew, a frame a retrace of 60 Hz") {
        launcher_run run({});
        for (const solid_frames& solid : retro_solids) {
            check_solid(run, solid, 60, {320, 240});
        }
    }

    TEST_CASE("3D_13H draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_polygoned_objects, objects_13h);
    }

    TEST_CASE("3D_LINE draws each object as the program built with it drew it; M moves to the next") {
        launcher_run run({});
        check_built_objects(run, demoscene::make_hidden_lines, objects_line);
    }

    TEST_CASE("RETRO's fills and line draw what the library's draw, clipped to the screen") {
        using demoscene::retro_poly::polygon_point;
        // What the library's RETRO_DrawFlatPolygon made of a quadrilateral off the top left and a
        // triangle off the bottom right
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 4> quad{{{.x = -6.5f, .y = -3.2f}, {.x = 8.7f, .y = -1.1f},
                                                  {.x = 6.2f, .y = 5.8f}, {.x = -4.1f, .y = 4.4f}}};
        const std::array <polygon_point, 3> corner{{{.x = 315.5f, .y = 235.3f}, {.x = 325.2f, .y = 238.9f},
                                                    {.x = 318.1f, .y = 245.7f}}};
        demoscene::retro_poly::draw_flat_polygon(screen, quad, 3);
        demoscene::retro_poly::draw_flat_polygon(screen, corner, 4);
        const std::vector <std::array <int, 3>> flat{
            {0, 0, 3}, {1, 0, 3}, {2, 0, 3}, {3, 0, 3}, {4, 0, 3}, {5, 0, 3}, {6, 0, 3}, {7, 0, 3}, {0, 1, 3},
            {1, 1, 3}, {2, 1, 3}, {3, 1, 3}, {4, 1, 3}, {5, 1, 3}, {6, 1, 3}, {0, 2, 3}, {1, 2, 3}, {2, 2, 3},
            {3, 2, 3}, {4, 2, 3}, {5, 2, 3}, {6, 2, 3}, {0, 3, 3}, {1, 3, 3}, {2, 3, 3}, {3, 3, 3}, {4, 3, 3},
            {5, 3, 3}, {6, 3, 3}, {0, 4, 3}, {1, 4, 3}, {2, 4, 3}, {3, 4, 3}, {4, 4, 3}, {5, 4, 3}, {315, 236, 4},
            {316, 236, 4}, {317, 236, 4}, {316, 237, 4}, {317, 237, 4}, {318, 237, 4}, {319, 237, 4},
            {316, 238, 4}, {317, 238, 4}, {318, 238, 4}, {319, 238, 4}, {316, 239, 4}, {317, 239, 4},
            {318, 239, 4}, {319, 239, 4}};
        CHECK(lit_of(screen) == flat);

        // RETRO_DrawGouraudPolygon's colours stepped along the edges and the rows
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> blended{{{.x = 100.2f, .y = 50.5f, .c = 10},
                                                     {.x = 108.7f, .y = 53.1f, .c = 30},
                                                     {.x = 102.4f, .y = 56.9f, .c = 20}}};
        demoscene::retro_poly::draw_gouraud_polygon(screen, blended);
        const std::vector <std::array <int, 3>> gouraud{
            {100, 51, 11}, {101, 51, 13}, {102, 51, 15}, {100, 52, 13}, {101, 52, 15}, {102, 52, 17},
            {103, 52, 19}, {104, 52, 21}, {105, 52, 23}, {101, 53, 14}, {102, 53, 16}, {103, 53, 18},
            {104, 53, 20}, {105, 53, 22}, {106, 53, 24}, {107, 53, 26}, {101, 54, 16}, {102, 54, 18},
            {103, 54, 20}, {104, 54, 22}, {105, 54, 24}, {106, 54, 26}, {101, 55, 17}, {102, 55, 19},
            {103, 55, 21}, {104, 55, 23}};
        CHECK(lit_of(screen) == gouraud);

        // Off the left edge: the colours step across the pixels not drawn too
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> left{{{.x = -4.3f, .y = 30.2f, .c = 10},
                                                  {.x = 5.6f, .y = 31.1f, .c = 30},
                                                  {.x = -1.2f, .y = 36.8f, .c = 20}}};
        demoscene::retro_poly::draw_gouraud_polygon(screen, left);
        const std::vector <std::array <int, 3>> gouraud_left{
            {0, 31, 17}, {1, 31, 19}, {2, 31, 21}, {3, 31, 23}, {4, 31, 25}, {0, 32, 18}, {1, 32, 20},
            {2, 32, 22}, {3, 32, 24}, {0, 33, 18}, {1, 33, 20}, {2, 33, 22}, {0, 34, 19}, {1, 34, 21}};
        CHECK(lit_of(screen) == gouraud_left);

        // RETRO_DrawPhongPolygon's normals from facing the light to facing away, its colours held to
        // 5 to 14
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> shone{{{.x = 60.5f, .y = 20.2f, .nz = -1},
                                                   {.x = 68.9f, .y = 22.4f, .nz = 1},
                                                   {.x = 61.3f, .y = 26.8f, .nx = 1}}};
        demoscene::retro_poly::draw_phong_polygon(screen, shone, {.nz = -1, .nn = 1, .c = 5, .cintensity = 10});
        const std::vector <std::array <int, 3>> phong{
            {60, 21, 14}, {61, 21, 14}, {62, 21, 14}, {63, 21, 14}, {60, 22, 14}, {61, 22, 13}, {62, 22, 12},
            {63, 22, 8}, {64, 22, 5}, {65, 22, 5}, {66, 22, 5}, {67, 22, 5}, {60, 23, 12}, {61, 23, 11},
            {62, 23, 8}, {63, 23, 5}, {64, 23, 5}, {65, 23, 5}, {66, 23, 5}, {60, 24, 10}, {61, 24, 8},
            {62, 24, 5}, {63, 24, 5}, {64, 24, 5}, {61, 25, 8}, {62, 25, 5}};
        CHECK(lit_of(screen) == phong);

        // Every normal facing the light: c + cintensity, held to the colour below it
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> facing{{{.x = 80.2f, .y = 30.1f, .nz = -1},
                                                    {.x = 86.7f, .y = 31.4f, .nz = -1},
                                                    {.x = 81.3f, .y = 35.9f, .nz = -1}}};
        demoscene::retro_poly::draw_phong_polygon(screen, facing, {.nz = -1, .nn = 1, .c = 5, .cintensity = 10});
        CHECK(std::ranges::count(screen, std::uint8_t{14}) == 18);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 240 - 18);

        // On the VGA's 200 rows: what the library drew on its 240, less the rows past 199
        std::vector <std::uint8_t> vga(320 * 200, 0);
        const std::array <polygon_point, 3> low{{{.x = 10.5f, .y = 196.2f, .c = 7},
                                                 {.x = 14.8f, .y = 197.1f, .c = 9},
                                                 {.x = 11.2f, .y = 203.9f, .c = 8}}};
        demoscene::retro_poly::draw_gouraud_polygon(vga, low);
        const std::vector <std::array <int, 3>> clipped{
            {10, 197, 7}, {11, 197, 7}, {12, 197, 8}, {13, 197, 8}, {10, 198, 7}, {11, 198, 7}, {12, 198, 8},
            {13, 198, 8}, {10, 199, 7}, {11, 199, 7}, {12, 199, 8}};
        CHECK(lit_of(vga) == clipped);

        // RETRO_DrawLine on the top row, off the left, off the bottom right, a point, and drawn backwards
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, 100, 0, 104, 1, 6);
        demoscene::retro_gfx::draw_line(screen, -3, 5, 4, 7, 2);
        demoscene::retro_gfx::draw_line(screen, 318, 230, 322, 245, 3);
        demoscene::retro_gfx::draw_line(screen, 50, 50, 50, 50, 4);
        demoscene::retro_gfx::draw_line(screen, 30, 12, 26, 10, 5);
        const std::vector <std::array <int, 3>> lines{
            {100, 0, 6}, {101, 0, 6}, {102, 0, 6}, {103, 1, 6}, {104, 1, 6}, {0, 6, 2}, {1, 6, 2}, {2, 6, 2},
            {3, 7, 2}, {4, 7, 2}, {26, 10, 5}, {27, 11, 5}, {28, 11, 5}, {29, 12, 5}, {30, 12, 5}, {50, 50, 4},
            {318, 230, 3}, {318, 231, 3}, {318, 232, 3}, {318, 233, 3}, {319, 234, 3}, {319, 235, 3},
            {319, 236, 3}};
        CHECK(lit_of(screen) == lines);
    }

    TEST_CASE("RETRO's flat shading lights a face by its cosine to a light of any length, above the model's c") {
        // What the library drew of this triangle with c 10, its own colour 5, cintensity 20 and the
        // light (0, 0, -2): 4344 pixels in CLAMP(15 + 20·0.873 - 10, 10, 35)
        demoscene::retro_model model =
            demoscene::retro_model::load("v -1 -1 0\nv 1 -1 1\nv 0 1 0\nf 1/1/1 3/1/1 2/1/1\n");
        model.c = 10;
        model.cintensity = 20;
        model.set_face_color(0, 5);
        model.set_light_source(0, 0, -2);
        model.rotate(0, 0, 0);
        model.project();
        std::vector <std::uint8_t> screen(320 * 240, 0);
        model.render_flat_shaded(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{22}) == 4344);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 240 - 4344);
    }

    TEST_CASE("RETRO's OBJ loader keeps the normals, or gives each vertex its own, and works out the faces'") {
        // A vn line short of a number has 0 for it
        const demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 2 0 0\nv 0 3 0\nvn 0 0 2\nvn 1 2\nf 1/1/1 2/1/2 3/1/1\n");
        REQUIRE(model.normals().size() == 2);
        CHECK(model.normals()[0].nz == 2.0f);
        CHECK(model.normals()[0].nn == 2.0f);
        CHECK(model.normals()[1].ny == 2.0f);
        CHECK(model.normals()[1].nz == 0.0f);
        CHECK(model.normals()[1].nn == std::sqrt(5.0f));
        REQUIRE(model.faces().size() == 1);
        CHECK(model.faces()[0].normal == std::array <int, 5>{0, 1, 0, 0, 0});
        // (v0 - v1) × (v0 - v2)
        CHECK(model.faces()[0].facenormal.nx == 0.0f);
        CHECK(model.faces()[0].facenormal.ny == 0.0f);
        CHECK(model.faces()[0].facenormal.nz == 6.0f);
        CHECK(model.faces()[0].facenormal.nn == 6.0f);

        // No vn line: each vertex's own normal, from the origin, and the corners' vertices' normals,
        // whatever the face's lines name
        const demoscene::retro_model own = demoscene::retro_model::load(
            "v 3 4 0\nv 0 0 0\nv 1 0 0\nf 3/1/9 1/1/9 2/1/9\n");
        REQUIRE(own.normals().size() == 3);
        CHECK(own.normals()[0].nx == 3.0f);
        CHECK(own.normals()[0].ny == 4.0f);
        CHECK(own.normals()[0].nn == 5.0f);
        CHECK(own.normals()[2].nn == 1.0f);
        CHECK(own.faces()[0].normal == std::array <int, 5>{2, 0, 1, 0, 0});
        CHECK(own.faces()[0].facenormal.nz == 4.0f);

        // A face short of corners has vertex 0 for them: (0, 1, 0), (0, 0, 1) and (1, 0, 0) here; or
        // zeros where there is no vertex
        const demoscene::retro_model short_face = demoscene::retro_model::load(
            "v 1 0 0\nv 0 1 0\nv 0 0 1\nf 2/1/1 3/1/1\n");
        CHECK(short_face.faces()[0].facenormal.nx == 1.0f);
        CHECK(short_face.faces()[0].facenormal.ny == 1.0f);
        CHECK(short_face.faces()[0].facenormal.nz == 1.0f);
        CHECK(demoscene::retro_model::load("f\n").faces()[0].facenormal.nn == 0.0f);

        // With no vn line the corners' normals are not used: 0 names none, and is no error
        const demoscene::retro_model unnamed = demoscene::retro_model::load("v 0 0 0\nv 1 0 0\nf 2/1/0 1/1/0\n");
        CHECK(unnamed.faces()[0].normal == std::array <int, 5>{1, 0, 0, 0, 0});

        for (const std::string_view bad : {"vn 0 0 1\nv 0 0 0\nf 1/1/2\n", "vn 0 0 1\nv 0 0 0\nf 1/1/0\n",
                                           "vn nan 0 0\n", "vn 1 inf 0\n", "vn 1 2 1e40\n",
                                           "v 0 0 0\nf 1/1/-2147483648\nvn 0 0 1\n"}) {
            CAPTURE(bad);
            CHECK_THROWS_AS(static_cast <void>(demoscene::retro_model::load(bad)), std::invalid_argument);
        }
    }

    TEST_CASE("u_3d's checkfront is the sign of the turn in Pascal's 16 bits") {
        CHECK(demoscene::bas_3d::checkfront(0, 0, 0, 10, 10, 0));
        CHECK_FALSE(demoscene::bas_3d::checkfront(0, 0, 10, 0, 0, 10));
        CHECK_FALSE(demoscene::bas_3d::checkfront(0, 0, 10, 10, 20, 20));      // a line: 0
        CHECK(demoscene::bas_3d::checkfront(0, 0, 200, 0, 0, 200));            // -40000, 25536 in 16 bits
    }

    TEST_CASE("u_vga's vga_line steps as the unit does: a steep line one row past its end") {
        using pixels = std::vector <std::pair <int, int>>;
        const auto line = [](int x1, int y1, int x2, int y2) {
            std::vector <std::uint8_t> screen(64000, 0);
            demoscene::bas_3d::vga_line(screen, x1, y1, x2, y2, 5);
            return pixels_of(screen, 5);
        };
        CHECK(line(10, 10, 12, 14) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(line(12, 14, 10, 10) == pixels{{10, 10}, {10, 11}, {10, 12}, {11, 13}, {12, 14}, {12, 15}});
        CHECK(line(10, 10, 14, 12) == pixels{{10, 10}, {11, 10}, {12, 11}, {13, 12}, {14, 12}});
        CHECK(line(14, 10, 10, 12) == pixels{{13, 10}, {14, 10}, {12, 11}, {10, 12}, {11, 12}});
        CHECK(line(20, 30, 16, 30) == pixels{{16, 30}, {17, 30}, {18, 30}, {19, 30}, {20, 30}});
        CHECK(line(7, 50, 7, 47) == pixels{{7, 47}, {7, 48}, {7, 49}, {7, 50}});
        CHECK(line(318, 5, 322, 5) == pixels{{318, 5}, {319, 5}, {0, 6}, {1, 6}, {2, 6}});    // past the edge
        CHECK(line(10, 199, 10, 203) == pixels{{10, 199}});                                  // past the end
    }

    TEST_CASE("3D_13H's next object goes on with the angles, and the last object's next is the first") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_polygoned_objects();
        const auto second = [&effect] {
            for (int i = 0; i < 120; ++i) {
                step(*effect, 1.0f / 120.0f);
            }
        };
        step(*effect, 1.5f / 70.0f);
        second();
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects_13h[0].frames[1]);
        step(*effect, 0.0f, neutrino::key::m);
        second();
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == objects_13h[1].frames[2]);   // cube, frame 141
        for (std::size_t i = 1; i < objects_13h.size(); ++i) {
            step(*effect, 0.0f, neutrino::key::m);
        }
        second();
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == deca_frame_211);
    }

    TEST_CASE("the DAC keeps the low 6 bits of each byte a program writes to it") {
        launcher_run run({});
        dac_probe probe;
        step(probe, 1.5f / 70.0f);
        const std::vector <neutrino::color> shot = drawn(run, probe, {320, 200});
        CHECK(std::ranges::count(shot, neutrino::color(0, 44, 255)) == 64000);   // 0, 11 and 63 of 63
    }

    TEST_CASE("3DL4A fills a letter seen edge-on, its corners on one row, to the end the polygon before left") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_polygoned_l4a();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 31; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == l4a_frame_32);
    }

    TEST_CASE("3DHEXASH draws its five nearest faces only") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_shaded_hexagon();
        step(*effect, 1.5f / 70.0f);
        for (int i = 0; i < 26; ++i) {
            step(*effect, 1.0f / 70.0f);
        }
        CHECK(fnv1a(drawn(run, *effect, {320, 200})) == hexash_frame_27);
    }

    TEST_CASE("clipped_polygon fills each row from its smaller end to its larger, clipped to the screen") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::clipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{10, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        CHECK(std::ranges::count(screen, 1) == 11 * 41);

        std::vector <std::uint8_t> covered(64000, 0);
        demoscene::clipped_polygon{}.fill(covered, {-30, 400, 400, -30}, {-5, -5, 250, 250}, 2);
        CHECK(std::ranges::count(covered, 2) == 64000);

        std::vector <std::uint8_t> off(64000, 0);
        demoscene::clipped_polygon{}.fill(off, {10, 50, 50, 10}, {200, 200, 210, 210}, 3);
        demoscene::clipped_polygon{}.fill(off, {10, 50, 50, 10}, {-20, -20, -1, -1}, 3);
        CHECK(std::ranges::count(off, 3) == 0);
    }

    TEST_CASE("clipped_polygon keeps its row ends between fills, as the programs' stack does") {
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::clipped_polygon{}.fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(fresh, 15, 2) == std::pair{0, 20});        // the other end from the table of 0s

        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::clipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 2);
        CHECK(run_of(screen, 15, 2) == std::pair{20, 50});      // the other end the square left
        CHECK(std::ranges::count(screen, 2) == 31);
    }

    TEST_CASE("unclipped_polygon fills from one pixel left of a row's smaller end, not where an end is 0") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::unclipped_polygon polygon;
        polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 20}, 1);
        CHECK(run_of(screen, 9, 1) == std::pair{-1, -1});
        for (const int y : {10, 15, 20}) {
            CAPTURE(y);
            CHECK(run_of(screen, y, 1) == std::pair{9, 50});
        }
        CHECK(run_of(screen, 21, 1) == std::pair{-1, -1});
        polygon.fill(screen, {0, 40, 40, 0}, {30, 30, 40, 40}, 2);
        CHECK(std::ranges::count(screen, 2) == 0);

        polygon.fill(screen, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(run_of(screen, 15, 3) == std::pair{19, 50});      // the other end the square left
        std::vector <std::uint8_t> fresh(64000, 0);
        demoscene::unclipped_polygon{}.fill(fresh, {20, 30, 30, 20}, {15, 15, 15, 15}, 3);
        CHECK(std::ranges::count(fresh, 3) == 0);               // the other end 0, from the table

        std::vector <std::uint8_t> edges(64000, 0);
        demoscene::unclipped_polygon{}.fill(edges, {1, 319, 319, 1}, {0, 0, 199, 199}, 4);
        CHECK(std::ranges::count(edges, 4) == 64000);
    }

    TEST_CASE("unclipped_polygon throws for a corner off the screen, drawing nothing") {
        std::vector <std::uint8_t> screen(64000, 0);
        demoscene::unclipped_polygon polygon;
        CHECK_THROWS_AS(polygon.fill(screen, {-1, 50, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 320, 50, 10}, {10, 10, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, -1, 20, 20}, 1), std::out_of_range);
        CHECK_THROWS_AS(polygon.fill(screen, {10, 50, 50, 10}, {10, 10, 20, 200}, 1), std::out_of_range);
        CHECK(std::ranges::count(screen, 0) == 64000);
    }
}

TEST_SUITE("demoscene::oldskewlish") {
    using frames_card::lit_pixels;
    namespace gfx = demoscene::oldskewlish_gfx;

    // The expected pixels are what the framework's own functions drew on the same calls
    TEST_CASE("Turpeau's discs and outlines draw what his framework draws, clipped to the screen") {
        std::vector <std::uint8_t> screen(320 * 200, 0);
        gfx::draw_circle(screen, 3, 0, 3, 5);       // the middle row is not drawn on row 0
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 1, 5}, {1, 1, 5}, {2, 1, 5}, {3, 1, 5}, {4, 1, 5}, {5, 1, 5}, {6, 1, 5}, {2, 2, 5}, {3, 2, 5},
            {4, 2, 5}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 318, 198, 3, 6);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {317, 196, 6}, {318, 196, 6}, {319, 196, 6}, {315, 197, 6}, {316, 197, 6}, {317, 197, 6},
            {318, 197, 6}, {319, 197, 6}, {315, 198, 6}, {316, 198, 6}, {317, 198, 6}, {318, 198, 6},
            {319, 198, 6}, {315, 199, 6}, {316, 199, 6}, {317, 199, 6}, {318, 199, 6}, {319, 199, 6}});
        std::ranges::fill(screen, std::uint8_t{0});
        std::fill_n(screen.begin() + 50 * 320 + 40, 10, std::uint8_t{250});
        gfx::add_circle(screen, 45, 50, 2, 9, 252);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {43, 49, 9}, {44, 49, 9}, {45, 49, 9}, {46, 49, 9}, {47, 49, 9}, {40, 50, 250}, {41, 50, 250},
            {42, 50, 250}, {43, 50, 252}, {44, 50, 252}, {45, 50, 252}, {46, 50, 252}, {47, 50, 252},
            {48, 50, 250}, {49, 50, 250}, {43, 51, 9}, {44, 51, 9}, {45, 51, 9}, {46, 51, 9}, {47, 51, 9}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle_outline(screen, 1, 2, 4, 7);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {4, 0, 7}, {5, 1, 7}, {5, 2, 7}, {5, 3, 7}, {4, 4, 7}, {3, 5, 7}, {0, 6, 7}, {1, 6, 7}, {2, 6, 7}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, 100, 201, 3, 4);   // centred below the screen: its top rows only
        gfx::add_circle(screen, 10, 202, 4, 9, 255);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {9, 199, 9}, {10, 199, 9}, {11, 199, 9}, {99, 199, 4}, {100, 199, 4}, {101, 199, 4}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_circle(screen, -10, 50, 3, 1);
        gfx::draw_circle(screen, 330, 50, 3, 1);
        gfx::add_circle(screen, 160, -10, 3, 1, 255);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200);
    }

    TEST_CASE("Turpeau's sprites, images and palettes are his framework's") {
        const gfx::image brush = gfx::quadratic_sprite(24, 24, 32, 0, 0);
        REQUIRE(brush.pixels.size() == 24u * 24u);
        CHECK(brush.pixels[12 * 24 + 12] == 32);
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 12 * 24, brush.pixels.begin() + 13 * 24) ==
              std::vector <std::uint8_t>{0, 2, 5, 8, 10, 13, 16, 18, 21, 24, 26, 29, 32, 29, 26, 24, 21, 18, 16, 13,
                                         10, 8, 5, 2});
        CHECK(std::vector <std::uint8_t>(brush.pixels.begin() + 5 * 24, brush.pixels.begin() + 6 * 24) ==
              std::vector <std::uint8_t>{0, 0, 0, 1, 3, 5, 7, 9, 10, 11, 12, 13, 13, 13, 12, 11, 10, 9, 7, 5, 3, 1, 0,
                                         0});
        int sum = 0;
        for (const std::uint8_t p : brush.pixels) {
            sum += p;
        }
        CHECK(sum == 4632);
        const gfx::image smoothed = gfx::quadratic_sprite(6, 4, 40, 1, 1);
        CHECK(smoothed.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 0,
                                                            0, 0, 40, 40, 40, 0, 0, 0, 40, 40, 40, 0});

        std::vector <std::uint8_t> screen(320 * 200, 0);
        std::fill_n(screen.begin() + 315, 5, std::uint8_t{200});
        std::fill_n(screen.begin() + 320 + 315, 5, std::uint8_t{200});
        gfx::add_image(screen, smoothed, 316, -2, 230);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {315, 0, 200}, {316, 0, 200}, {317, 0, 200}, {318, 0, 230}, {319, 0, 230}, {315, 1, 200},
            {316, 1, 200}, {317, 1, 200}, {318, 1, 230}, {319, 1, 230}});
        std::ranges::fill(screen, std::uint8_t{0});
        gfx::draw_image(screen, smoothed, -3, 197);
        CHECK(lit_pixels(screen, 320) == std::vector <std::array <int, 3>>{
            {0, 198, 40}, {1, 198, 40}, {0, 199, 40}, {1, 199, 40}});

        const auto f = [](double v) { return static_cast <float>(v); };
        const auto lighting = gfx::lighting_gradient(0, 255, {f(0.05), f(0.05), f(0.05)}, {f(0.8), f(0.2), f(0.2)},
                                                     {f(0.9), f(0.9), f(0.9)}, 20);
        const auto trig = gfx::trigonometric_gradient(0, 255, {{{f(0.5), f(0.5), f(0.5)}, {f(0.5), f(0.5), f(0.5)},
                                                                {f(1.0), f(1.0), f(0.5)}, {f(0.0), f(0.9), f(0.3)}}});
        REQUIRE(lighting.size() == 256u);
        REQUIRE(trig.size() == 256u);
        std::vector <std::uint32_t> lit_every_17;
        std::vector <std::uint32_t> trig_every_17;
        for (std::size_t i = 0; i < 256; i += 17) {
            lit_every_17.push_back(lighting[i]);
            trig_every_17.push_back(trig[i]);
        }
        CHECK(lit_every_17 == std::vector <std::uint32_t>{
            0x0c0c0c, 0x221212, 0x371717, 0x4b1c1c, 0x5f2121, 0x722626, 0x842a2a, 0x952e2e, 0xa43333, 0xb53939,
            0xca4545, 0xec6060, 0xff9191, 0xffd2d2, 0xffffff, 0xffffff});
        CHECK(trig_every_17 == std::vector <std::uint32_t>{
            0xffe658, 0xf3fc3f, 0xd4fc2a, 0xa6e618, 0x72bf0b, 0x3f8c02, 0x185800, 0x022a02, 0x020b0b, 0x180018,
            0x3f0b2a, 0x722a3f, 0xa65858, 0xd48c72, 0xf3bf8c, 0xffe6a6});
    }

    TEST_CASE("a one-entry gradient takes its start, and components past a byte wrap as on x86") {
        const auto f = [](double v) { return static_cast <float>(v); };
        // t = 0: d = 0, so only the ambient light: 0.2·255 = 51, 0.4·255 = 102, 0.6·255 = 153
        CHECK(gfx::lighting_gradient(7, 7, {f(0.2), f(0.4), f(0.6)}, {1, 1, 1}, {1, 1, 1}, 4) ==
              std::vector <std::uint32_t>{0x336699});
        // -0.5·255 = -127.5 → -127 → 0x81; cos 0 = 1: 1.5·255 = 382.5 → 382 → 0x7e; 0.25·255 → 63
        CHECK(gfx::trigonometric_gradient(3, 3, {{{f(-0.5), f(0.5), f(0.25)}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}}}) ==
              std::vector <std::uint32_t>{0x817e3f});
    }
}

// Each reference run: the original built and run with its frames timed as the port times them
// (Gardhage's with his library, rand() from seed 1, 0 s then 1/60 s a frame; Turpeau's on his
// framework with its clock at 70 frames a second, or the older one's at 60), every frame of it
// matched by the port in a run of 300 to 500 frames.
TEST_SUITE("demoscene::particles") {
    using frames_card::check_frames;

    TEST_CASE("Space cycles particles.cpp and particle, each with its formula and description") {
        launcher_run run({});
        CHECK(frames_card::check_variants(50, {"particles.cpp:", "particle:"}) == 2);
    }

    TEST_CASE("Gardhage's explosions draw what particles.cpp drew, a frame a retrace of 60 Hz") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_exploding_particles();
        check_frames(run, *effect, 60, {320, 240}, {},
                     {{0, 0x6c85b8ad}, {60, 0x83f686dd}, {120, 0xa554a049}, {399, 0xb8cbcb75}});
    }

    TEST_CASE("Turpeau's flows draw what particle drew; D changes the drawing and M the flow") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200}, {}, {{70, 0x44a5504a}, {140, 0x0e46a1a2}, {399, 0xa6b8e334}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200}, {{0, neutrino::key::d}}, {{200, 0x08433da1}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = demoscene::make_particle_flows();
            check_frames(run, *effect, 70, {320, 200},
                         {{0, neutrino::key::d}, {1, neutrino::key::d}, {2, neutrino::key::m}},
                         {{100, 0xdf197282}, {399, 0x001f7023}});
        }
    }
}

TEST_SUITE("demoscene::tunnels and zooms") {
    using frames_card::check_frames;

    TEST_CASE("the raycast tunnel draws what raycast-tunnel drew on the port's texture; Space changes the algorithm") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = frames_card::make_card(51);
            REQUIRE(effect != nullptr);
            check_frames(run, *effect, 60, {320, 200}, {}, {{0, 0x121da2cf}, {60, 0x8ad6fb85}, {120, 0xa4a20a6d}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = frames_card::make_card(51);
            check_frames(run, *effect, 60, {320, 200}, {{150, neutrino::key::space}, {300, neutrino::key::space}},
                         {{200, 0x24d5e8b9}, {399, 0x0efd795c}});
        }
    }

    TEST_CASE("the raycast tunnel's ray along the axis, cast on the first frame, reads texel 0") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = frames_card::make_card(51);
        REQUIRE(effect != nullptr);
        step(*effect, 0, neutrino::key::space);  // every pixel, from the first frame on
        step(*effect, 1.5f / 60);                // the first: no time yet, the camera rolled only
        const std::vector <neutrino::color> pixels = drawn(run, *effect, {320, 200});
        const std::uint32_t c = demoscene::tunnel_texture::palette(0)[demoscene::tunnel_texture::make(2)[0]];
        CHECK(pixels[100 * 320 + 160] == neutrino::color(static_cast <std::uint8_t>(c >> 16),
                                                         static_cast <std::uint8_t>(c >> 8),
                                                         static_cast <std::uint8_t>(c)));
    }

    TEST_CASE("the chaos zoom draws what chaoszm drew; Space swaps the palette") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = frames_card::make_card(52);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::space}},
                     {{70, 0xd94eda3f}, {140, 0xe992d6e2}, {299, 0x54530c46}, {350, 0x15a5cfd3}});
    }
}

namespace bas_units_test {

/// A Bas program whose run() is a test's, its routines opened to the test.
class program final : public demoscene::bas_program {
public:
    using script = std::function <demoscene::retrace_task(program&)>;

    explicit program(script s) : m_script(std::move(s)) {}

    using bas_program::clearkeybuf;
    using bas_program::clearpal;
    using bas_program::cls;
    using bas_program::cyclepal;
    using bas_program::delay;
    using bas_program::displaypic;
    using bas_program::fadedown;
    using bas_program::fademax;
    using bas_program::fadepal;
    using bas_program::fadeup;
    using bas_program::flip;
    using bas_program::getpal;
    using bas_program::keypressed;
    using bas_program::movesprabs;
    using bas_program::putback;
    using bas_program::putsprite;
    using bas_program::random;
    using bas_program::randomize;
    using bas_program::retraces;
    using bas_program::scalepic;
    using bas_program::setpal;
    using bas_program::setrgb;
    using bas_program::setvideo;
    using bas_program::vga_fill;
    using bas_program::virtual_screen;
    using bas_program::vretrace;
    using bas_program::waitkey;

    std::vector <std::uint64_t> marks;      // retraces() where the script marked them
    std::vector <int> numbers;              // what the script drew from random()
    int runs = 0;

private:
    demoscene::retrace_task run() override {
        ++runs;
        return m_script(*this);
    }

    script m_script;
};

/// Runs @p p for @p frames retraces, a frame each, pressing Enter before those in @p enter.
void retraces(program& p, int frames, std::vector <int> enter = {}) {
    for (int f = 0; f < frames; ++f) {
        const bool press = std::ranges::find(enter, f) != enter.end();
        step(p, (f == 0 ? 1.5f : 1.0f) / 70, press ? std::optional <neutrino::key>(neutrino::key::return_key)
                                                  : std::nullopt);
    }
}

} // namespace bas_units_test

TEST_SUITE("demoscene::bas units") {
    using bas_units_test::program;
    using pal_type = demoscene::bas_program::pal_type;

    TEST_CASE("a run goes on from each vretrace at the next frame and starts again when it ends") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.vretrace();
            self.marks.push_back(self.retraces());
        });
        bas_units_test::retraces(p, 5);
        // run 1: frames 0, 1 and 3, where it ends; run 2 starts in frame 3 and waits in 4
        CHECK(p.marks == std::vector <std::uint64_t>{0, 1, 3, 0, 1});
        CHECK(p.runs == 2);
    }

    TEST_CASE("the time of day goes on from one run to the next") {
        launcher_run run({});
        // the first run waits from second 0 to frame 140 and ends in frame 150, where the
        // second starts at 149/70 s, in second 2: its waitkey(1) goes on at 4 s, frame 280,
        // its own 130th
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            for (int i = 0; i < 10; ++i) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 285);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 140, 0, 130});
    }

    TEST_CASE("the work after retrace j - 1 sees the time of day of retrace j - 1") {
        launcher_run run({});
        // after 70 retraces the time is still in second 0, so waitkey(1) goes on at 140
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 70; ++i) {
                co_await self.vretrace();
            }
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 200);
        CHECK(p.marks == std::vector <std::uint64_t>{70, 140});
    }

    TEST_CASE("each fade takes 64 retraces") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.retraces());
            co_await self.fadeup(pal_type{});
            self.marks.push_back(self.retraces());
            co_await self.fadedown();
            self.marks.push_back(self.retraces());
            co_await self.fademax();
            self.marks.push_back(self.retraces());
            co_await self.fadepal(pal_type{});
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 300);
        CHECK(p.marks == std::vector <std::uint64_t>{0, 64, 128, 192, 256});
    }

    TEST_CASE("an exception in a task the run awaits comes out of the frame") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            const auto fail = [](program& owner) -> demoscene::retrace_task {
                co_await owner.vretrace();
                throw std::logic_error("the routine's own");
            };
            co_await fail(self);
            self.marks.push_back(1);
        });
        step(p, 1.5f / 70);
        CHECK_THROWS_AS(step(p, 1.0f / 70), std::logic_error);
        CHECK(p.marks.empty());
    }

    TEST_CASE("what a run throws comes out of the frame") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.vretrace();
            throw std::logic_error("the program's own");
        });
        step(p, 1.5f / 70);
        CHECK_THROWS_AS(step(p, 1.0f / 70), std::logic_error);
    }

    TEST_CASE("waitkey(n) goes on as the time of day passes its second by n, or at Enter, emptying the buffer") {
        launcher_run run({});
        // Enter twice before the first waitkey: it goes on at once and empties the buffer, so the
        // next, called in frame 65 (second 0), goes on in frame 70·(0 + 1 + 1) = 140; the next,
        // called in 141 (second 2), in 70·(2 + 2 + 1) = 350
        program p([](program& self) -> demoscene::retrace_task {
            for (int i = 0; i < 64; ++i) {
                co_await self.vretrace();
            }
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.waitkey(1);
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            co_await self.waitkey(2);
            self.marks.push_back(self.retraces());
            co_await self.waitkey(5);
            self.marks.push_back(self.retraces());
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.waitkey(0);
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 600, {10, 11, 400, 500});
        // waitkey(5) from 350 ends at Enter in 400; waitkey(0) waits for a key only, to 500
        CHECK(p.marks == std::vector <std::uint64_t>{64, 140, 350, 400, 0, 500});
    }

    TEST_CASE("Enter waits in the buffer until the program takes it; a run's end empties it") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.vretrace();
            self.marks.push_back(self.keypressed() ? 1 : 0);
            co_await self.vretrace();
        });
        // Enter before frame 1: the run sees it there and ends in frame 2, where the next
        // starts with the buffer empty
        bas_units_test::retraces(p, 4, {1});
        CHECK(p.marks == std::vector <std::uint64_t>{0, 1, 0, 0});
    }

    TEST_CASE("a waitkey called as another went on counts from the second that turned") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.waitkey(1);           // called in second 0: on in frame 140, at 2 s
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);           // called at 2 s: on in frame 280
            self.marks.push_back(self.retraces());
            co_await self.waitkey(-2);          // its second already passed: on at once
            self.marks.push_back(self.retraces());
            co_await self.waitkey(1);           // still at 4 s: on in frame 420
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 500);
        CHECK(p.marks == std::vector <std::uint64_t>{140, 280, 280, 420});
    }

    TEST_CASE("u_pal's fades are its integer steps, set a retrace after each was worked out") {
        launcher_run run({});
        pal_type to{};
        to[1] = {63, 10, 1};
        to[2] = {0, 63, 0};
        std::vector <pal_type> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.clearpal();
            co_await self.fadeup(to);
            co_await self.vretrace();
            co_await self.fademax();
            pal_type mid{};
            mid[1] = {0, 63, 31};
            co_await self.fadepal(mid);
            co_await self.fadedown();
            for (;;) {
                co_await self.vretrace();
            }
        });
        for (int f = 0; f < 4 * 64 + 4; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.getpal());
        }
        using entry = std::array <std::uint8_t, 3>;
        CHECK(seen[0][1] == entry{0, 0, 0});           // fadeup's k = 1 not yet set
        CHECK(seen[1][1] == entry{0, 0, 0});           // 63·1 div 64
        CHECK(seen[2][1] == entry{1, 0, 0});           // 63·2 div 64
        CHECK(seen[33][1] == entry{32, 5, 0});         // k = 33
        CHECK(seen[64][1] == entry{63, 10, 1});
        CHECK(seen[64][2] == entry{0, 63, 0});
        CHECK(seen[65][1] == entry{63, 10, 1});        // the vretrace between
        // fademax from frame 66: (63 - c)·k div 64 + c, k = 1 to 64
        CHECK(seen[66][1] == entry{63, 10, 1});
        CHECK(seen[97][1] == entry{63, 36, 32});       // k = 32: 53·32/64 + 10, 62·32/64 + 1
        CHECK(seen[129][1] == entry{63, 63, 63});
        CHECK(seen[129][0] == entry{63, 63, 63});
        // fadepal to mid from frame 130, k = 63 to 0: mid + (63 - mid)·k / 64, truncated
        CHECK(seen[130][1] == entry{62, 63, 62});      // 63·63/64 = 62, 0; 32·63/64 = 31 + 31
        CHECK(seen[130][2] == entry{62, 62, 62});
        CHECK(seen[193][1] == entry{0, 63, 31});
        CHECK(seen[193][2] == entry{0, 0, 0});
        // fadedown from frame 194: c·k div 64, k = 63 to 0
        CHECK(seen[194][1] == entry{0, 62, 30});
        CHECK(seen[257][1] == entry{0, 0, 0});
    }

    TEST_CASE("fadepal truncates a falling step towards zero, as idiv did") {
        launcher_run run({});
        pal_type from{};
        from[5] = {10, 0, 63};
        pal_type to{};
        to[5] = {0, 10, 0};
        std::vector <pal_type> seen;
        program p([&](program& self) -> demoscene::retrace_task {
            self.setpal(from);
            co_await self.fadepal(to);
            for (;;) {
                co_await self.vretrace();
            }
        });
        for (int f = 0; f < 40; ++f) {
            step(p, (f == 0 ? 1.5f : 1.0f) / 70);
            seen.push_back(p.getpal());
        }
        using entry = std::array <std::uint8_t, 3>;
        // k = 63 in frame 1: 10·63/64 = 9; -10·63/64 = -9 (not -10) + 10 = 1; 63·63/64 = 62
        CHECK(seen[1][5] == entry{9, 1, 62});
        // k = 33 in frame 31: 330/64 = 5; -330/64 = -5 + 10 = 5; 2079/64 = 32
        CHECK(seen[31][5] == entry{5, 5, 32});
    }

    TEST_CASE("cyclepal turns its entries round by one, up or down, and setrgb keeps 6 bits") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.vretrace();
            }
        });
        step(p, 1.5f / 70);
        pal_type pal{};
        for (std::size_t i = 0; i < pal.size(); ++i) {
            pal[i] = {static_cast <std::uint8_t>(i % 64), 0, 0};
        }
        p.setpal(pal);
        p.cyclepal(1, 4, 1);
        using entry = std::array <std::uint8_t, 3>;
        CHECK(p.getpal()[1] == entry{4, 0, 0});
        CHECK(p.getpal()[2] == entry{1, 0, 0});
        CHECK(p.getpal()[4] == entry{3, 0, 0});
        CHECK(p.getpal()[5] == entry{5, 0, 0});
        p.setpal(pal);
        p.cyclepal(0, 255, -1);
        CHECK(p.getpal()[0] == entry{1, 0, 0});
        CHECK(p.getpal()[254] == entry{255 % 64, 0, 0});
        CHECK(p.getpal()[255] == entry{0, 0, 0});
        p.setpal(pal);
        p.cyclepal(0, 255, 0);                         // 0 turns them down, as -1 does
        CHECK(p.getpal()[0] == entry{1, 0, 0});
        CHECK(p.getpal()[255] == entry{0, 0, 0});
        p.setpal(pal);
        p.cyclepal(9, 3, 1);                           // the loop never runs: entry 9 takes 3's
        CHECK(p.getpal()[9] == entry{3, 0, 0});
        CHECK(p.getpal()[8] == entry{8, 0, 0});
        p.setpal(pal);
        p.cyclepal(9, 3, -1);                          // and entry 3 takes 9's
        CHECK(p.getpal()[3] == entry{9, 0, 0});
        CHECK(p.getpal()[4] == entry{4, 0, 0});
        p.setrgb(7, 64 + 5, 128 + 6, 255);
        CHECK(p.getpal()[7] == entry{5, 6, 63});
    }

    TEST_CASE("setvideo clears the screen to the BIOS's DAC; displaypic places a picture, on the screen only") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            for (;;) {
                co_await self.vretrace();
            }
        });
        step(p, 1.5f / 70);
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6};
        p.displaypic(318, 198, pic, 2, 2);
        CHECK(p.virtual_screen()[198 * 320 + 318] == 1);
        CHECK(p.virtual_screen()[199 * 320 + 319] == 4);
        CHECK_THROWS_AS(p.displaypic(319, 0, pic, 2, 1), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 199, pic, 1, 2), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(-1, 0, pic, 1, 1), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 0, pic, 4, 2), std::out_of_range);
        CHECK_THROWS_AS(p.displaypic(0, 0, pic, 7, 1), std::out_of_range);  // one pixel short
        p.displaypic(0, 0, pic, 3, 2);
        CHECK(p.virtual_screen()[320 + 2] == 6);
        p.setrgb(1, 1, 2, 3);
        p.setvideo();
        CHECK(std::ranges::count(p.virtual_screen(), std::uint8_t{0}) == 320 * 200);
        const neutrino::palette bios = neutrino::vga_palette();
        for (std::size_t i = 0; i < 256; ++i) {
            const neutrino::color c = bios.get_color(i);
            CAPTURE(i);
            REQUIRE(neutrino::from_vga6(p.getpal()[i][0], p.getpal()[i][1], p.getpal()[i][2]) == c);
        }
    }

    TEST_CASE("BOTS.PCX decodes to its 320x200 indices and palette") {
        launcher_run run({});
        const demoscene::indexed_picture& bots = demoscene::bots_picture();
        CHECK(bots.width == 320);
        CHECK(bots.height == 200);
        REQUIRE(bots.pixels.size() == 64000u);
        CHECK(bots.palette[0] == neutrino::color(0, 0, 0));
        CHECK_THROWS_AS((void) demoscene::decode_indexed_picture(std::vector <std::uint8_t>{1, 2, 3, 4}),
                        std::runtime_error);
    }

    TEST_CASE("a picture's rows are read whatever its rows' padding") {
        launcher_run run({});
        // a 3x2 PCX, 8 bits a pixel: its rows are 4 bytes, the last a pad
        std::vector <std::uint8_t> pcx(128, 0);
        pcx[0] = 10;
        pcx[1] = 5;
        pcx[2] = 1;
        pcx[3] = 8;
        pcx[8] = 2;                                     // xmax
        pcx[10] = 1;                                    // ymax
        pcx[65] = 1;                                    // planes
        pcx[66] = 4;                                    // bytes a row
        pcx[68] = 1;
        for (const std::uint8_t v : {1, 2, 3, 0, 4, 5, 6, 0}) {
            pcx.push_back(v);
        }
        pcx.push_back(12);
        for (int i = 0; i < 768; ++i) {
            pcx.push_back(static_cast <std::uint8_t>(i % 256));
        }
        const demoscene::indexed_picture picture = demoscene::decode_indexed_picture(pcx);
        CHECK(picture.width == 3);
        CHECK(picture.height == 2);
        CHECK(picture.pixels == std::vector <std::uint8_t>{1, 2, 3, 4, 5, 6});
        CHECK(picture.palette[1] == neutrino::color(3, 4, 5));
    }

    TEST_CASE("cls clears; flip copies over the start of a destination no shorter than its source") {
        std::vector <std::uint8_t> screen{1, 2, 3};
        program::cls(screen);
        CHECK(screen == std::vector <std::uint8_t>{0, 0, 0});
        const std::vector <std::uint8_t> from{1, 2, 3};
        std::vector <std::uint8_t> to{9, 9, 9, 9};
        program::flip(from, to);
        CHECK(to == std::vector <std::uint8_t>{1, 2, 3, 9});
        std::vector <std::uint8_t> shorter(2);
        CHECK_THROWS_AS(program::flip(from, shorter), std::out_of_range);
    }

    TEST_CASE("putsprite draws a sprite but its seethru colour, or-ed in when transparant; putback undoes it") {
        std::vector <std::uint8_t> background(320 * 200, 0x10);
        std::vector <std::uint8_t> screen = background;
        const std::vector <std::uint8_t> picture{1, 0, 2, 3, 4, 0};
        program::sprite_rec sprite;
        sprite.xsize = 3;
        sprite.ysize = 2;
        sprite.buf = picture;
        sprite.seethru = 0;
        program::movesprabs(sprite, 317, 198);
        program::putsprite(sprite, screen);
        const auto at = [&](int x, int y) { return screen[static_cast <std::size_t>(y * 320 + x)]; };
        CHECK(at(317, 198) == 1);
        CHECK(at(318, 198) == 0x10);
        CHECK(at(319, 198) == 2);
        CHECK(at(317, 199) == 3);
        CHECK(at(318, 199) == 4);
        CHECK(at(319, 199) == 0x10);
        CHECK(at(316, 198) == 0x10);
        CHECK(sprite.px == 317);
        CHECK(sprite.py == 198);
        // moved, or-ed in, then put back where it was last drawn
        sprite.transparant = true;
        program::movesprabs(sprite, 0, 0);
        program::putsprite(sprite, screen);
        CHECK(at(0, 0) == 0x11);
        CHECK(at(2, 0) == 0x12);
        CHECK(at(1, 1) == 0x14);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        program::movesprabs(sprite, 100, 100);
        program::putback(background, screen, sprite);
        CHECK(at(0, 0) == 0x10);
        CHECK(at(2, 1) == 0x10);
        CHECK(at(317, 198) == 1);
        CHECK(sprite.px == 0);
        // off the screen, or a picture shorter than its size
        for (const auto& [x, y] : {std::pair {318, 0}, std::pair {0, 199}, std::pair {-1, 0}, std::pair {0, -1}}) {
            CAPTURE(x);
            CAPTURE(y);
            program::movesprabs(sprite, x, y);
            CHECK_THROWS_AS(program::putsprite(sprite, screen), std::out_of_range);
        }
        program::movesprabs(sprite, 0, 0);
        std::vector <std::uint8_t> short_screen(320 * 1);
        CHECK_THROWS_AS(program::putsprite(sprite, short_screen), std::out_of_range);
        CHECK_THROWS_AS(program::putback(background, short_screen, sprite), std::out_of_range);
        CHECK_THROWS_AS(program::putback(short_screen, screen, sprite), std::out_of_range);
        sprite.buf = std::span <const std::uint8_t>(picture).first(5);
        CHECK_THROWS_AS(program::putsprite(sprite, screen), std::out_of_range);
    }

    TEST_CASE("a CEL is its header's width and height of pixels after its 6-bit palette") {
        std::vector <std::uint8_t> file(32 + 768 + 6, 0);
        file[0] = 0x19;
        file[1] = 0x91;
        file[2] = 3;                // width
        file[4] = 2;                // height
        file[10] = 8;               // bits a pixel
        file[12] = 6;               // pixels
        file[32 + 3] = 63;          // colour 1 red
        file[32 + 768 + 5] = 9;
        const demoscene::indexed_picture picture = demoscene::decode_cel(file);
        CHECK(picture.width == 3);
        CHECK(picture.height == 2);
        CHECK(picture.pixels == std::vector <std::uint8_t>{0, 0, 0, 0, 0, 9});
        CHECK(picture.palette[1].r == 255);
        CHECK(picture.palette[1].g == 0);
        // not a CEL, another depth, a size other than width by height, or the file cut short
        for (const auto& [byte, value] : {std::pair {std::size_t {0}, 0x1a}, std::pair {std::size_t {10}, 9},
                                          std::pair {std::size_t {12}, 5}, std::pair {std::size_t {12}, 7}}) {
            CAPTURE(byte);
            CAPTURE(value);
            std::vector <std::uint8_t> bad = file;
            bad[byte] = static_cast <std::uint8_t>(value);
            CHECK_THROWS_AS((void) demoscene::decode_cel(bad), std::runtime_error);
        }
        file.pop_back();
        CHECK_THROWS_AS((void) demoscene::decode_cel(file), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::decode_cel(std::span <const std::uint8_t>(file).first(799)),
                        std::runtime_error);
    }

    TEST_CASE("vga_fill fills a rectangle of the 320-wide screen, both corners included") {
        std::vector <std::uint8_t> screen(320 * 3);
        program::vga_fill(screen, 318, 1, 319, 2, 7);
        CHECK(frames_card::lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{318, 1, 7}, {319, 1, 7}, {318, 2, 7}, {319, 2, 7}});
        CHECK_THROWS_AS(program::vga_fill(screen, 0, 0, 320, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, 0, 2, 0, 3, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, 1, 0, 0, 0, 7), std::out_of_range);
        CHECK_THROWS_AS(program::vga_fill(screen, -1, 0, 0, 0, 7), std::out_of_range);
    }

    TEST_CASE("scalepic draws a picture by nearest pixels into a rectangle, mirrored by its corners' order") {
        // a 4x2 picture into 2x2: columns 0 and round(1·4/2) = 2, rows 0 and 1
        const std::vector <std::uint8_t> pic{1, 2, 3, 4, 5, 6, 7, 8};
        std::vector <std::uint8_t> screen(64000);
        program::scalepic(pic, 4, 2, 10, 20, 11, 21, screen);
        CHECK(frames_card::lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 1}, {11, 20, 3}, {10, 21, 5}, {11, 21, 7}});
        program::cls(screen);
        program::scalepic(pic, 4, 2, 11, 21, 10, 20, screen);
        CHECK(frames_card::lit_pixels(screen, 320) ==
              std::vector <std::array <int, 3>>{{10, 20, 7}, {11, 20, 5}, {10, 21, 3}, {11, 21, 1}});
    }

    TEST_CASE("scalepic clips a rectangle wider than the screen to 320 columns, rounding halves up") {
        // 4 pixels over 512 columns: column i shows round(i / 128), 64 and 192 the halves
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        program::scalepic(pic, 4, 1, 0, 0, 511, 0, screen);
        for (int x = 0; x < 320; ++x) {
            CAPTURE(x);
            CHECK(screen[static_cast <std::size_t>(x)] == (x < 64 ? 1 : x < 192 ? 2 : 3));
        }
        CHECK(std::all_of(screen.begin() + 320, screen.end(), [](std::uint8_t c) { return c == 0; }));
    }

    TEST_CASE("scalepic throws for a rectangle off the screen and for a picture shorter than it reads") {
        const std::vector <std::uint8_t> pic{1, 2, 3, 4};
        std::vector <std::uint8_t> screen(64000);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, -1, 0, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 318, 0, 321, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 318, 0, 320, 0, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 198, 0, 200, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 0, 1, 1, std::span <std::uint8_t>(screen).first(63999)),
                        std::out_of_range);
        // row 3 of four shows the picture's row round(3·2/4) = 2, which a 2x2 picture has not
        CHECK_THROWS_AS(program::scalepic(pic, 2, 2, 0, 0, 3, 3, screen), std::out_of_range);
        CHECK_THROWS_AS(program::scalepic(pic, 0, 2, 0, 0, 3, 3, screen), std::out_of_range);
    }

    TEST_CASE("random draws Turbo Pascal's numbers, from a seed of 0 until randomize sets it from the time") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(0));
            // 12:00:00.00: the seed is 0x00000c00
            self.randomize();
            self.numbers.push_back(self.random(100));
            // 105 retraces on, 12:00:01.50: the seed is 0x01320c00
            for (int i = 0; i < 106; ++i) {
                co_await self.vretrace();
            }
            self.randomize();
            self.numbers.push_back(self.random(100));
            self.numbers.push_back(self.random(320));
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 110);
        CHECK(p.numbers == std::vector <int>{0, 3, 0, 39, 20, 224});
    }

    TEST_CASE("a run starts again from a seed of 0") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            self.numbers.push_back(self.random(100));
            self.randomize();
            co_await self.vretrace();
        });
        bas_units_test::retraces(p, 2);
        CHECK(p.numbers == std::vector <int>{0, 0});
    }

    TEST_CASE("delay waits for the retraces its milliseconds reach, the rest of a frame kept for the next") {
        launcher_run run({});
        program p([](program& self) -> demoscene::retrace_task {
            co_await self.delay(100);           // 7 retraces
            self.marks.push_back(self.retraces());
            co_await self.delay(7);             // 0.49 of one: none
            self.marks.push_back(self.retraces());
            co_await self.delay(8);             // 0.56 more: the retrace, 0.05 of the next
            self.marks.push_back(self.retraces());
            co_await self.delay(-5);
            self.marks.push_back(self.retraces());
            co_await self.delay(13);            // 0.91 more: none
            self.marks.push_back(self.retraces());
            co_await self.vretrace();           // the frame's end, and the time kept gone
            co_await self.delay(50);            // 3.5: three, then the wait to the fourth
            self.marks.push_back(self.retraces());
            co_await self.vretrace();
            self.marks.push_back(self.retraces());
            co_await self.delay(10);            // 0.7, the rest gone with the retrace
            self.marks.push_back(self.retraces());
            for (;;) {
                co_await self.vretrace();
            }
        });
        bas_units_test::retraces(p, 30);
        CHECK(p.marks == std::vector <std::uint64_t>{7, 7, 8, 8, 8, 12, 13, 13});
    }
}

TEST_SUITE("demoscene::turbo_pascal reals") {
    namespace tp = demoscene::turbo_pascal;

    // The cases are from a table Borland Pascal 7 wrote of Round(i * (w / d)) for w of 320 and
    // 200, d and i up to 1024, which the software arithmetic gives for all of them.
    TEST_CASE("the software quotient is rounded to 40 significant bits") {
        // 5/14 · 2^41 = 785365448411.43
        const tp::real r = tp::software_quotient(320, 896);
        CHECK(r.mantissa == 785365448411u);
        CHECK(r.shift == 41);
        const tp::real exact = tp::software_quotient(320, 128);
        CHECK(exact.mantissa == 687194767360u);   // 2.5 · 2^38
        CHECK(exact.shift == 38);
        CHECK_THROWS_AS((void) tp::software_quotient(1, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::software_quotient(0, 0), std::invalid_argument);
    }

    TEST_CASE("the software Round takes halves away from 0, and a product a hair under one down") {
        CHECK(tp::software_rounded_product(1, tp::software_quotient(320, 128)) == 3);
        CHECK(tp::software_rounded_product(3, tp::software_quotient(320, 128)) == 8);
        // 21 · 320/896 is 7.5, but the quotient rounded to 40 bits makes it a hair under
        CHECK(tp::software_rounded_product(21, tp::software_quotient(320, 896)) == 7);
        CHECK(tp::software_rounded_product(77, tp::software_quotient(320, 896)) == 27);
        CHECK(tp::software_rounded_product(5, tp::software_quotient(1, 2)) == 3);
        CHECK(tp::software_rounded_product(0, tp::software_quotient(1, 3)) == 0);
        // halves, as BP7 rounded them: 3·(200/48)'s 41-bit product rounds up to 12.5, then to 13;
        // 3·(320/384)'s 42-bit one rounds up to 2.5, then to 3
        CHECK(tp::software_rounded_product(3, tp::software_quotient(200, 48)) == 13);
        CHECK(tp::software_rounded_product(3, tp::software_quotient(320, 384)) == 3);
    }

    TEST_CASE("a software Real keeps 40 significant bits, rounding halves away from 0") {
        // PLOT's sine of π/6: a double's, just under a half, is the half as a Real
        CHECK(tp::software_real(std::sin(std::numbers::pi / 6)) == 0.5);
        CHECK(tp::software_real(-std::sin(std::numbers::pi / 6)) == -0.5);
        CHECK(std::sin(std::numbers::pi / 6) < 0.5);
        const double ulp = std::ldexp(1.0, -39);            // of a Real in [1, 2)
        CHECK(tp::software_real(1 + ulp) == 1 + ulp);
        CHECK(tp::software_real(1 + ulp / 2) == 1 + ulp);   // a half, away from 0
        CHECK(tp::software_real(-1 - ulp / 2) == -1 - ulp);
        CHECK(tp::software_real(1 + ulp / 4) == 1);
        CHECK(tp::software_real(1 + 3 * ulp / 4) == 1 + ulp);
        CHECK(tp::software_real(0.0) == 0.0);
        CHECK(tp::software_real(std::ldexp(1 + ulp / 2, 100)) == std::ldexp(1 + ulp, 100));
        CHECK(tp::software_real(std::ldexp(1 + ulp / 4, -100)) == std::ldexp(1.0, -100));
    }

    TEST_CASE("the 80x87's Round takes halves to even") {
        const tp::real half = tp::fpu_quotient(1, 2);
        CHECK(tp::fpu_rounded_product(1, half) == 0);
        CHECK(tp::fpu_rounded_product(3, half) == 2);
        CHECK(tp::fpu_rounded_product(5, half) == 2);
        CHECK(tp::fpu_rounded_product(1, tp::fpu_quotient(5, 2)) == 2);
        CHECK(tp::fpu_rounded_product(21, tp::fpu_quotient(320, 896)) == 7);
        const tp::real third = tp::fpu_quotient(1, 3);
        CHECK(third.mantissa == 733007751851u);   // 2^41 / 3 = 733007751850.67
        CHECK(third.shift == 41);
        CHECK_THROWS_AS((void) tp::fpu_quotient(1, 0), std::invalid_argument);
        CHECK_THROWS_AS((void) tp::fpu_quotient(0, 0), std::invalid_argument);
    }
}

TEST_SUITE("demoscene::palette fades") {
    using frames_card::check_frames;
    using frames_card::make_card;

    // The hashes are of the programs' frames in a reference run: Bas's built with BP7 and his
    // units, run in an emulated PC; Gardhage's built from his source on a fixed clock.
    TEST_CASE("Space cycles PALTEST, XFADE, COPPER7 and Gardhage's fade, each with its formula and description") {
        launcher_run run({});
        CHECK(frames_card::check_variants(53, {"PALTEST:", "XFADE:", "COPPER7:", "fade:"}) == 4);
    }

    TEST_CASE("PALTEST fades BOTS.PCX up, to a blue scale, cycles it until Enter, to white, back and down") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{1000, neutrino::key::return_key}},
                     {{64, 0x3678538c}, {160, 0x382832c4}, {600, 0xd2821b06}, {1000, 0xba69fd87},
                      {1100, 0x644773c5}, {1220, 0x7587ad05}, {1317, 0xf5caf5c5}});
    }

    TEST_CASE("XFADE cross-fades its credits, the shared pixels holding their colour") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{70, 0xbe1a14f3}, {500, 0x95dd2442}, {1000, 0x3b2ba1de}, {1999, 0x11154927}});
    }

    TEST_CASE("COPPER7's text rows fade in by the colour each row's scanlines take") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        step(*effect, 0.0f, neutrino::key::space);
        // from frame 100 on, the port's own: the reference run drew the BIOS font's glyphs the
        // engine had then, of which some were not IBM's; the port reads them as the program did
        check_frames(run, *effect, 70, {640, 400}, {},
                     {{10, 0x219005c1}, {100, 0xb8db7ace}, {300, 0xfebb7516}, {480, 0x96c4f5b6}});
    }

    TEST_CASE("Gardhage's fade brings BOTS.PCX in from black and out again") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(53);
        REQUIRE(effect != nullptr);
        for (int i = 0; i < 3; ++i) {
            step(*effect, 0.0f, neutrino::key::space);
        }
        check_frames(run, *effect, 60, {320, 240}, {},
                     {{100, 0x8a83a0b1}, {300, 0xb4e12917}, {700, 0x53397999}, {1499, 0x53965196}});
    }
}

TEST_SUITE("demoscene::picture scales") {
    using frames_card::check_frames;
    using frames_card::make_card;

    TEST_CASE("Space cycles SCALE, EFFECT3 and EFFECT5, each with its formula and description") {
        launcher_run run({});
        CHECK(frames_card::check_variants(54, {"SCALE:", "EFFECT3:", "EFFECT5:"}) == 3);
    }

    TEST_CASE("the logo and its palette are the EFFECT programs' tables") {
        const auto& logo = demoscene::bas_logo::pixels();
        CHECK(std::vector <std::uint8_t>(logo.begin(), logo.begin() + 8) ==
              std::vector <std::uint8_t>{0, 0, 0, 0, 242, 242, 2, 180});
        CHECK(logo[16] == 180);
        CHECK(logo.back() == 1);
        const auto& pal = demoscene::bas_logo::palette();
        CHECK(std::vector <std::uint8_t>(pal.begin(), pal.begin() + 6) == std::vector <std::uint8_t>{0, 0, 0, 2, 2, 2});
        CHECK(std::vector <std::uint8_t>(pal.end() - 6, pal.end()) == std::vector <std::uint8_t>{52, 52, 52, 63, 0, 0});
        CHECK(std::ranges::all_of(pal, [](std::uint8_t c) { return c < 64; }));
    }

    // The hashes are of the programs' pictures in a reference run: Bas's built with BP7 and his
    // units, run in an emulated PC. SCALE's loops that wait for no retrace drew passes as fast as
    // that PC let them, and a pass a retrace here, so from its turns on the frames are the
    // pictures its passes left.
    TEST_CASE("SCALE bounces BOTS.PCX until Enter, turns two copies until Enter, then zooms in") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::return_key}, {600, neutrino::key::return_key}},
                     {{70, 0x1a3726c2}, {200, 0x87b4160a}, {300, 0xe2b61d51}, {450, 0x85298bcd},
                      {599, 0x6ba6eb84}, {650, 0xee02f1bd}, {799, 0x05368046}});
    }

    TEST_CASE("EFFECT3 blows the logo up a pixel size a retrace") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x97356030}, {10, 0x312eb0a6}, {19, 0x5baa01aa}});
    }

    TEST_CASE("EFFECT5 scales the logo up from 2x1 pixels, a size a retrace") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(54);
        REQUIRE(effect != nullptr);
        step(*effect, 0.0f, neutrino::key::space);
        step(*effect, 0.0f, neutrino::key::space);
        check_frames(run, *effect, 70, {320, 200}, {}, {{0, 0xfa302a49}, {50, 0x55328157}, {99, 0x76632552}});
    }
}

TEST_SUITE("demoscene::floor and checkerboards") {
    using frames_card::check_frames;
    using frames_card::make_card;

    // The hashes are of Turpeau's samples' frames, built from his source on a fixed clock.
    // From frame 610 a row's texture steps add up past an int's range, and wrap as on x86.
    TEST_CASE("the floor turns and bobs under its fog as floor drew it") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(55);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {},
                     {{100, 0x18d5a8d7}, {300, 0x8c9120b6}, {599, 0xe5b4092e}, {610, 0x552a0cd5}, {700, 0x2e8a98f1},
                      {899, 0x08ecbc6a}});
    }

    TEST_CASE("the checkerboards draw what checkbrd drew; Space moves to the next of its three") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(56);
        REQUIRE(effect != nullptr);
        check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::space}, {600, neutrino::key::space}},
                     {{100, 0xe55da1f7}, {299, 0x94c29f70}, {450, 0xc57a6ed7}, {750, 0x173c095e}, {899, 0x459f6e67}});
    }
}
TEST_SUITE("demoscene::mask") {
    using frames_card::check_frames;
    using frames_card::make_card;

    // The hashes are of maskdemo's frames, built with Gardhage's RETRO library on a fixed clock
    // of 60 Hz, its keys pressed at the same frames: its help off, flat, Gouraud and Phong
    // shaded texture mapping, the bump map on and off, the metal and Phong environment maps,
    // dots, wireframe, texture mapping again, its rotation off, each turn key held 10 frames,
    // its help on and Gouraud again.
    TEST_CASE("maskdemo draws what its program drew, in each of its modes and as its keys turn it") {
        using neutrino::key;
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(57);
        REQUIRE(effect != nullptr);
        std::vector <frames_card::frame_key> keys{
            {200, key::h}, {300, key::num_1}, {450, key::num_2}, {600, key::num_3}, {750, key::b}, {900, key::m},
            {1000, key::b}, {1100, key::p}, {1200, key::o}, {1250, key::b}, {1300, key::d}, {1400, key::w},
            {1500, key::t}, {1550, key::r}};
        int from = 1560;
        for (const key held : {key::i, key::k, key::x, key::z, key::j, key::l, key::comma, key::period}) {
            for (int n = 0; n < 10; ++n) {
                keys.push_back({from + n, held});
            }
            from += 15;
        }
        keys.insert(keys.end(), {{1700, key::h}, {1720, key::r}, {1750, key::num_2}});
        // the distance keys, held while it turns, leave it turning
        for (int n = 0; n < 10; ++n) {
            keys.push_back({1760 + n, key::period});
        }
        for (int n = 0; n < 5; ++n) {
            keys.push_back({1775 + n, key::comma});
        }
        check_frames(run, *effect, 60, {320, 240}, keys,
                     {{1, 0xca527911}, {199, 0x7c5cfecd}, {250, 0xf462d381}, {400, 0x2cbf266d}, {550, 0xd5e42511},
                      {700, 0x835079b9}, {850, 0xee428d2d}, {950, 0xec5d6bc9}, {1050, 0x6dbe3265},
                      {1150, 0x05f6288d}, {1240, 0x60771c45}, {1290, 0x0fb752b1}, {1350, 0x7cbaf3c5},
                      {1450, 0x96b138dd}, {1520, 0x0ea24339}, {1569, 0x2ef752f9}, {1599, 0x87c50b7d},
                      {1629, 0x1a612059}, {1659, 0x2313f1f9}, {1680, 0xb145f5d5}, {1710, 0x7f7b3a8d},
                      {1740, 0x211c9eb9}, {1765, 0xc1f874d1}, {1772, 0x7b4a1a31}, {1779, 0x18d4f7f1},
                      {1799, 0x1a0957c9}});
    }

    TEST_CASE("RETRO's median cut lights each colour 128 ways and gives each the nearest of its 256") {
        using demoscene::retro_color::rgb;
        // The palette entry nearest @p c, the first of equals
        const auto nearest = [](const demoscene::retro_color::optimal_palette& p, const rgb& c) {
            int best = 0;
            int distance = 12000;
            for (int n = 0; n < 256; ++n) {
                const rgb& e = p.palette[static_cast <std::size_t>(n)];
                const int d = (e.r - c.r) * (e.r - c.r) + (e.g - c.g) * (e.g - c.g) + (e.b - c.b) * (e.b - c.b);
                if (d < distance) {
                    distance = d;
                    best = n;
                }
            }
            return best;
        };
        // white: black at the shade turned furthest from the light, white facing it
        const std::array <rgb, 1> white{{{.r = 63, .g = 63, .b = 63}}};
        const auto lit = demoscene::retro_color::make_optimal_palette(white);
        CHECK(lit.shadetable[0] == nearest(lit, rgb{.r = 0, .g = 0, .b = 0}));
        CHECK(lit.shadetable[127] == nearest(lit, rgb{.r = 63, .g = 63, .b = 63}));
        // black has only the highlight: 0.7 of the light's 0.83, 63 times, at the shade facing it
        const std::array <rgb, 1> black{{{.r = 0, .g = 0, .b = 0}}};
        const auto shine = demoscene::retro_color::make_optimal_palette(black);
        CHECK(shine.shadetable[0] == nearest(shine, rgb{.r = 0, .g = 0, .b = 0}));
        CHECK(shine.shadetable[127] == nearest(shine, rgb{.r = 36, .g = 36, .b = 36}));
        CHECK(shine.shadetable[127] != shine.shadetable[0]);
        // the table past the colours given is 0
        CHECK(std::all_of(shine.shadetable.begin() + 128, shine.shadetable.end(),
                          [](std::uint8_t entry) { return entry == 0; }));
        // components past 6 bits are 63
        const std::array <rgb, 2> past{{{.r = 200, .g = 0, .b = 64}, {.r = 10, .g = 20, .b = 30}}};
        const std::array <rgb, 2> held{{{.r = 63, .g = 0, .b = 63}, {.r = 10, .g = 20, .b = 30}}};
        const auto a = demoscene::retro_color::make_optimal_palette(past);
        const auto b = demoscene::retro_color::make_optimal_palette(held);
        CHECK(a.shadetable == b.shadetable);
        for (std::size_t n = 0; n < 256; ++n) {
            CHECK(a.palette[n].r == b.palette[n].r);
            CHECK(a.palette[n].g == b.palette[n].g);
            CHECK(a.palette[n].b == b.palette[n].b);
            CHECK(a.palette[n].r <= 63);
            CHECK(a.palette[n].g <= 63);
            CHECK(a.palette[n].b <= 63);
        }
        const std::vector <rgb> too_many(33);
        CHECK_THROWS_AS((void) demoscene::retro_color::make_optimal_palette(too_many), std::invalid_argument);
        const std::vector <rgb> most(32);
        CHECK_NOTHROW((void) demoscene::retro_color::make_optimal_palette(most));
    }

    // The hashes, FNV-1a over the bytes, are of what RETRO's own functions gave for the same
    // inputs, built with GCC on x86.
    TEST_CASE("RETRO's median cut gives RETRO's palette and shade table for 32 colours") {
        using demoscene::retro_color::rgb;
        std::array <rgb, 32> colors{};
        for (std::size_t i = 0; i < colors.size(); ++i) {
            colors[i] = rgb{.r = static_cast <std::uint8_t>((i * 37) % 64),
                            .g = static_cast <std::uint8_t>((i * 37 + 11) % 64),
                            .b = static_cast <std::uint8_t>((i * 37 + 22) % 64)};
        }
        const auto cut = demoscene::retro_color::make_optimal_palette(colors);
        std::vector <std::uint8_t> palette;
        for (const rgb& c : cut.palette) {
            palette.insert(palette.end(), {c.r, c.g, c.b});
        }
        CHECK(fnv1a_bytes(palette) == 0x3e21b5ed);
        CHECK(fnv1a_bytes(cut.shadetable) == 0x49c48b25);
        CHECK(cut.palette[100].r == 18);
        CHECK(cut.palette[100].g == 23);
        CHECK(cut.palette[100].b == 1);
        CHECK(cut.palette[255].r == 58);
        CHECK(cut.shadetable[127] == 248);
        CHECK(cut.shadetable[2000] == 108);
        CHECK(cut.shadetable[4095] == 252);
    }

    TEST_CASE("RETRO's shaded texture fills draw what RETRO's draw where every coordinate varies") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> texmap(256 * 256);
        std::vector <std::uint8_t> envmap(256 * 256);
        std::vector <std::uint8_t> bumpmap(256 * 256);
        for (std::size_t i = 0; i < texmap.size(); ++i) {
            const std::size_t u = i % 256;
            const std::size_t v = i / 256;
            texmap[i] = static_cast <std::uint8_t>((u * 7 + v * 3) % 32);
            envmap[i] = static_cast <std::uint8_t>((u + 2 * v) % 256);
            bumpmap[i] = static_cast <std::uint8_t>((u * 3 + v * 5) % 256);
        }
        std::vector <std::uint8_t> table(4096);
        for (std::size_t i = 0; i < table.size(); ++i) {
            table[i] = static_cast <std::uint8_t>((i * 37 + i / 128) % 256);
        }
        // a quad leaning both ways
        std::array <polygon_point, 4> quad{{
            {.x = 30, .y = 20, .c = 10, .u = 5, .v = 9, .e = 12, .w = 40},
            {.x = 150, .y = 35, .c = 90, .u = 200, .v = 30, .e = 230, .w = 60},
            {.x = 170, .y = 140, .c = 120, .u = 180, .v = 250, .e = 200, .w = 220},
            {.x = 40, .y = 120, .c = 30, .u = 20, .v = 190, .e = 25, .w = 180},
        }};
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto drawn = [&screen](std::uint8_t under, const auto& fill) {
            std::ranges::fill(screen, under);
            fill();
            return fnv1a_bytes(screen);
        };
        namespace poly = demoscene::retro_poly;
        CHECK(drawn(0, [&] { poly::draw_texmap_gouraud_polygon(screen, quad, texmap, table); }) == 0xc8df8e16);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_polygon(screen, quad, texmap, envmap, table, 9); }) ==
              0x9e0638e0);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_polygon(screen, quad, texmap, {}, table, 9); }) == 0xce3b4f24);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, envmap, bumpmap, table, 9); })
              == 0xadfae91b);
        CHECK(drawn(0, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, {}, bumpmap, table, 9); }) ==
              0xce3b4f24);
        CHECK(drawn(0, [&] { poly::draw_envmap_polygon(screen, quad, envmap); }) == 0xae75b37a);
        CHECK(drawn(0, [&] { poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap); }) == 0xf38b139f);
        // texture rows of no number: RETRO's indices wrap them to row 0
        std::array <polygon_point, 4> rows = quad;
        for (polygon_point& p : rows) {
            p.v = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(0, [&] { poly::draw_texmap_polygon(screen, rows, texmap); }) == 0x5ba7a6d3);
        CHECK(drawn(0, [&] { poly::draw_envmap_bump_polygon(screen, rows, envmap, bumpmap); }) == 0x2a114e4c);
        // environment coordinates of no number: the bump fills draw 0 there, the others throw
        for (polygon_point& p : quad) {
            p.e = std::numeric_limits <float>::quiet_NaN();
        }
        CHECK(drawn(7, [&] { poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap); }) == 0x98c8ada0);
        CHECK(drawn(7, [&] { poly::draw_texmap_envmap_bump_polygon(screen, quad, texmap, envmap, bumpmap, table, 9); })
              == 0x98c8ada0);
        CHECK_THROWS_AS(poly::draw_envmap_polygon(screen, quad, envmap), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_texmap_envmap_polygon(screen, quad, texmap, envmap, table, 9), std::out_of_range);
        quad[0].u = std::numeric_limits <float>::quiet_NaN();
        CHECK_THROWS_AS(poly::draw_texmap_polygon(screen, quad, texmap), std::out_of_range);
        CHECK_THROWS_AS(poly::draw_envmap_bump_polygon(screen, quad, envmap, bumpmap), std::out_of_range);
    }

    TEST_CASE("RETRO's walks end at the screen and jump the steps far before it") {
        using demoscene::retro_poly::polygon_point;
        namespace poly = demoscene::retro_poly;
        std::vector <std::uint8_t> texmap(256 * 256);
        for (std::size_t i = 0; i < texmap.size(); ++i) {
            texmap[i] = static_cast <std::uint8_t>(((i % 256) * 7 + (i / 256) * 3) % 32);
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        // within the steps walked one by one, RETRO's pixels: a corner 4000 rows above the
        // screen, and a textured triangle reaching 10^9 rows below it, which RETRO walks to
        const std::array <polygon_point, 3> above{{{.x = -3000, .y = -4000}, {.x = 300, .y = 200},
                                                   {.x = 60, .y = 230}}};
        poly::draw_flat_polygon(screen, above, 5);
        CHECK(fnv1a_bytes(screen) == 0x6813fb14);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> below{{{.x = 10, .y = 5, .u = 0, .v = 0},
                                                   {.x = 300, .y = 1e9f, .u = 255, .v = 100},
                                                   {.x = 100, .y = 1e9f, .u = 50, .v = 255}}};
        poly::draw_texmap_polygon(screen, below, texmap);
        CHECK(fnv1a_bytes(screen) == 0x6ad58dc5);
        // lines whose steps off the screen are not taken: 3 million pixels long, and one from
        // off the screen's corner
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, -1000000, 50, 2000000, 120, 3);
        demoscene::retro_gfx::draw_line(screen, -3000, -1000, 400, 300, 4);
        CHECK(fnv1a_bytes(screen) == 0x6cafd12d);
        // lines from the lowest int to the highest, whose lengths overflow an int
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::draw_line(screen, -2147483647 - 1, 100, 2147483647, 100, 9);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 320);
        demoscene::retro_gfx::draw_line(screen, 160, -2147483647 - 1, 160, 2147483647, 8);
        CHECK(std::ranges::count(screen, std::uint8_t{8}) == 240);
        // a corner by the eye's plane, at the lowest int: the apex of a triangle 100 wide whose
        // sides, infinitely tall, stay at its x; their rows start and end there, so none is drawn
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> apex{{{.x = 150, .y = -std::numeric_limits <float>::infinity()},
                                                  {.x = 100, .y = 50}, {.x = 200, .y = 50}}};
        poly::draw_flat_polygon(screen, apex, 6);
        CHECK(std::ranges::count(screen, std::uint8_t{6}) == 0);
        // a row from 10^9 pixels left of the screen: its left end lies off the screen, so the
        // row is drawn from column 0 to its right end
        const std::array <polygon_point, 4> wide{{{.x = -1e9f, .y = 10}, {.x = 100, .y = 10},
                                                  {.x = 100, .y = 12}, {.x = -1e9f, .y = 12}}};
        poly::draw_flat_polygon(screen, wide, 7);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 200);
        CHECK(screen[10 * 320] == 7);
        CHECK(screen[11 * 320 + 99] == 7);
        CHECK(screen[11 * 320 + 100] == 0);
        // jumps whose sums are exact, so RETRO's steps one by one give RETRO's pixels: an edge from
        // 10^4 rows above the screen, and a Gouraud row from 10^4 columns left of it whose colour
        // is (x + 10000) / 64; both reach past the screen's far end, whose last row and column
        // are drawn
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> edge{{{.x = -4900, .y = -10000}, {.x = 250, .y = 300},
                                                  {.x = 330.46875f, .y = 300}}};
        poly::draw_flat_polygon(screen, edge, 6);
        CHECK(fnv1a_bytes(screen) == 0xd4338045);
        CHECK(screen[239 * 320 + 230] == 6);
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> row{{{.x = -10000, .y = 100, .c = 0}, {.x = 400, .y = 100, .c = 162.5f},
                                                 {.x = 400, .y = 110, .c = 162.5f}, {.x = -10000, .y = 110, .c = 0}}};
        poly::draw_gouraud_polygon(screen, row);
        CHECK(fnv1a_bytes(screen) == 0x6d0f9425);
        CHECK(screen[100 * 320] == 156);
        CHECK(screen[100 * 320 + 47] == 156);
        CHECK(screen[100 * 320 + 48] == 157);
        CHECK(screen[109 * 320 + 319] == 161);
    }

    TEST_CASE("RETRO's PCX loader reads the pixels right after the header and the palette from the file's end") {
        // a 3x2 picture, its window from (2, 5) to (4, 6): a run of three 5s, a 7, a run of one
        // 200 and a 9, then a palette whose first colour is 63, 1, 200
        std::vector <std::uint8_t> file(128, 0);
        file[0] = 10;
        file[4] = 2;
        file[6] = 5;
        file[8] = 4;
        file[10] = 6;
        for (const std::uint8_t b : {0xC3, 0x05, 0x07, 0xC1, 0xC8, 0x09}) {
            file.push_back(b);
        }
        std::vector <std::uint8_t> palette(768, 0);
        palette[0] = 63;
        palette[1] = 1;
        palette[2] = 200;
        palette[767] = 17;
        file.push_back(12);
        file.insert(file.end(), palette.begin(), palette.end());
        const demoscene::retro_image image = demoscene::load_retro_image(file);
        CHECK(image.width == 3);
        CHECK(image.height == 2);
        CHECK(image.data == std::vector <std::uint8_t>{5, 5, 5, 7, 200, 9});
        CHECK(image.palette[0].r == 63);
        CHECK(image.palette[0].g == 1);
        CHECK(image.palette[0].b == 200);
        CHECK(image.palette[255].b == 17);

        // not a PCX, a window of no pixels, a run past the picture, pixels cut short, a file
        // shorter than a palette
        std::vector <std::uint8_t> bad = file;
        bad[0] = 11;
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad = file;
        bad[8] = 1;
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad = file;
        bad[131] = 0xC3;                    // a run one past the picture's end
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad[131] = 0xC2;                    // a run to its end: the 9 after it is not read
        CHECK(demoscene::load_retro_image(bad).data == std::vector <std::uint8_t>{5, 5, 5, 7, 200, 200});
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(132)), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(127)), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(134)), std::runtime_error);
        bad = file;
        bad[131] = 0xC0;                    // a run of none takes its value and adds nothing
        bad.insert(bad.begin() + 133, std::uint8_t{6});
        CHECK(demoscene::load_retro_image(bad).data == std::vector <std::uint8_t>{5, 5, 5, 7, 6, 9});
    }

    TEST_CASE("RETRO's font puts its glyphs' set bits, the lowest leftmost, as RETRO_PutPixel puts a pixel") {
        std::vector <std::uint8_t> screen(320 * 240, 0);
        demoscene::retro_font::put_string(screen, "-", 10, 20, 9);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 6);
        for (int x = 10; x < 16; ++x) {
            CHECK(screen[static_cast <std::size_t>(23 * 320 + x)] == 9);
        }
        // a glyph a step of 8; past a row's end onto the next
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_font::put_string(screen, " -", 308, 0, 4);
        for (int n = 0; n < 6; ++n) {
            CHECK(screen[static_cast <std::size_t>(3 * 320 + 316 + n)] == 4);
        }
        CHECK(std::ranges::count(screen, std::uint8_t{4}) == 6);

        // RETRO_PutPixel: a row of 320, off its end on the next; nothing off the 240 rows or the buffer
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_gfx::put_pixel(screen, 320, 0, 1);
        demoscene::retro_gfx::put_pixel(screen, -1, 2, 2);
        demoscene::retro_gfx::put_pixel(screen, 0, -1, 3);
        demoscene::retro_gfx::put_pixel(screen, 0, 240, 3);
        demoscene::retro_gfx::put_pixel(screen, -1, 0, 3);
        CHECK(screen[320] == 1);
        CHECK(screen[2 * 320 - 1] == 2);
        CHECK(std::ranges::count(screen, std::uint8_t{3}) == 0);
        std::vector <std::uint8_t> short_screen(320 * 200, 0);
        demoscene::retro_gfx::put_pixel(short_screen, 0, 220, 3);
        demoscene::retro_gfx::put_pixel(short_screen, 319, 199, 5);
        CHECK(std::ranges::count(short_screen, std::uint8_t{3}) == 0);
        CHECK(short_screen.back() == 5);
        std::vector <std::uint8_t> tall_screen(320 * 241, 0);
        demoscene::retro_gfx::put_pixel(tall_screen, 1, 240, 3);
        demoscene::retro_gfx::put_pixel(tall_screen, 320, 239, 5);
        CHECK(std::ranges::count(tall_screen, std::uint8_t{3}) == 0);
        CHECK(tall_screen[240 * 320] == 5);

        // positions past an int's end wrap, as the x86 build's ints do, here onto no pixel
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_font::put_string(screen, "--", 2147483647 - 3, 0, 1);
        demoscene::retro_font::put_string(screen, "-", 0, 2147483647 - 1, 1);
        CHECK(std::ranges::count(screen, std::uint8_t{1}) == 0);

        CHECK_THROWS_AS(demoscene::retro_font::put_string(screen, "a\n", 0, 0, 1), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_font::put_string(screen, "\x80", 0, 0, 1), std::invalid_argument);
        CHECK_NOTHROW(demoscene::retro_font::put_string(screen, " ~\x7f", 0, 0, 1));
    }

    TEST_CASE("RETRO's shaded texture fills look a texel and its shade up in the shade table") {
        using demoscene::retro_poly::polygon_point;
        // a 4x2 square at (20, 10), the texture all 3; the table at 3·128 + s gives 100 + s
        const auto square = [](float c, float e, float w) {
            return std::array <polygon_point, 4>{{{.x = 20, .y = 10, .c = c, .u = 0, .v = 0, .e = e, .w = w},
                                                  {.x = 24, .y = 10, .c = c, .u = 4, .v = 0, .e = e, .w = w},
                                                  {.x = 24, .y = 12, .c = c, .u = 4, .v = 0, .e = e, .w = w},
                                                  {.x = 20, .y = 12, .c = c, .u = 0, .v = 0, .e = e, .w = w}}};
        };
        std::vector <std::uint8_t> texture(256 * 256, 3);
        std::vector <std::uint8_t> table(4096, 0);
        for (int s = 0; s < 128; ++s) {
            table[static_cast <std::size_t>(3 * 128 + s)] = static_cast <std::uint8_t>(100 + s);
        }
        // an environment map of e + w at (e, w), a bump map rising 1 a texel across
        std::vector <std::uint8_t> envmap(256 * 256, 0);
        std::vector <std::uint8_t> bumpmap(256 * 256, 0);
        for (std::size_t i = 0; i < envmap.size(); ++i) {
            envmap[i] = static_cast <std::uint8_t>(i % 256 + i / 256);
            bumpmap[i] = static_cast <std::uint8_t>(i % 256);
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const auto row = [&screen](int y) {
            std::vector <int> pixels;
            for (int x = 19; x < 25; ++x) {
                pixels.push_back(screen[static_cast <std::size_t>(y * 320 + x)]);
            }
            return pixels;
        };
        using pixels = std::vector <int>;

        demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(5.9f, 0, 0), texture, table);
        CHECK(row(10) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(11) == pixels{0, 105, 105, 105, 105, 0});
        CHECK(row(12) == pixels{0, 0, 0, 0, 0, 0});

        // the shade from the map at (e, w), or the one given
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 20, 7.5f), texture, envmap, table, 9);
        CHECK(row(10) == pixels{0, 127, 127, 127, 127, 0});
        demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 20, 7.5f), texture, {}, table, 9);
        CHECK(row(10) == pixels{0, 109, 109, 109, 109, 0});
        demoscene::retro_poly::draw_envmap_polygon(screen, square(0, 40, 2), envmap);
        CHECK(row(11) == pixels{0, 42, 42, 42, 42, 0});

        // the bump map's slope across (u stepping 1 a pixel) and down (u stepping 4 over the
        // square's 2 rows, so 2), held to the map: at u = 0 the step back reads u = 0
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_envmap_bump_polygon(screen, square(0, 40, 40), envmap, bumpmap);
        CHECK(row(10) == pixels{0, 83, 85, 86, 86, 0});
        CHECK(row(11) == pixels{0, 83, 85, 86, 86, 0});
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 20, 20), texture, envmap, bumpmap,
                                                               table, 9);
        CHECK(row(10) == pixels{0, 143, 145, 146, 146, 0});
        demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 20, 20), texture, {}, bumpmap,
                                                               table, 9);
        CHECK(row(11) == pixels{0, 109, 109, 109, 109, 0});

        // a texel and shade past the table, either way; maps of other sizes
        std::vector <std::uint8_t> high(256 * 256, 31);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(200, 0, 0), high, table),
                        std::out_of_range);
        std::vector <std::uint8_t> low(256 * 256, 0);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(-5, 0, 0), low, table),
                        std::out_of_range);
        const std::span <const std::uint8_t> short_map = std::span(texture).first(256 * 255);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_gouraud_polygon(screen, square(0, 0, 0), short_map, table),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_envmap_polygon(screen, square(0, 0, 0), texture, short_map,
                                                                          table, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_envmap_polygon(screen, square(0, 0, 0), short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_envmap_bump_polygon(screen, square(0, 0, 0), envmap, short_map),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_envmap_bump_polygon(screen, square(0, 0, 0), texture,
                                                                               envmap, short_map, table, 0),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's OBJ loader scales texture coordinates by the program's scale; dots and wireframes") {
        const demoscene::retro_model own = demoscene::retro_model::load("vt 0.5 2\n", 1);
        REQUIRE(own.uvs().size() == 1);
        CHECK(own.uvs()[0].u == 0.5f);
        CHECK(own.uvs()[0].v == 2.0f);
        const demoscene::retro_model scaled = demoscene::retro_model::load("vt 0.5 2\n");
        CHECK(scaled.uvs()[0].u == 128.0f);
        CHECK(scaled.uvs()[0].v == 512.0f);

        // a triangle facing away: drawn as a wireframe, which sorts all faces, but not as hidden
        // lines; its vertices as dots in colour c
        demoscene::retro_model model = demoscene::retro_model::load("v 0 0 0\nv 0 1 0\nv 1 0 0\nf 1/1/1 3/1/1 2/1/1\n");
        model.c = 7;
        model.rotate(0, 0, 0);
        model.project(50, 160, 120, 250);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        model.render_hidden_lines(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 0);
        model.render_wireframe(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) > 100);
        std::ranges::fill(screen, std::uint8_t{0});
        model.render_dots(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 3);
        CHECK(screen[120 * 320 + 160] == 7);
        CHECK(screen[120 * 320 + 210] == 7);
        CHECK(screen[170 * 320 + 160] == 7);

        // a normal of no length: its environment coordinates are no number; the bump fill draws
        // 0 there, and the plain one throws where RETRO's reads outside its map
        demoscene::retro_model flat = demoscene::retro_model::load(
            "v 0 0 0\nv 0 1 0\nv 1 0 0\nvt 0 0\nvn 0 0 0\nf 1/1/1 2/1/1 3/1/1\n");
        flat.c = 128;
        flat.cintensity = 90;
        flat.rotate(0, 0, 0);
        flat.project(50, 160, 120, 250);
        const std::vector <std::uint8_t> map(256 * 256, 9);
        std::ranges::fill(screen, std::uint8_t{4});
        flat.render_environment(screen, map, map);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) > 1000);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 0);
        CHECK_THROWS_AS(flat.render_environment(screen, map, {}), std::out_of_range);

        // a face lit head-on, flat shaded: its shade, 128 exactly, is held to the last of 128
        demoscene::retro_model facing = demoscene::retro_model::load(
            "v 0 0 0\nv 0 1 0\nv 1 0 0\nvt 0 0\nvn 0 0 -1\nf 1/1/1 2/1/1 3/1/1\n");
        facing.c = 0;
        facing.set_light_source(0, 0, -1);
        facing.rotate(0, 0, 0);
        facing.project(50, 160, 120, 250);
        const std::vector <std::uint8_t> threes(256 * 256, 3);
        std::vector <std::uint8_t> shades(256 * 128);
        for (std::size_t i = 0; i < shades.size(); ++i) {
            shades[i] = static_cast <std::uint8_t>(i % 251);
        }
        std::ranges::fill(screen, std::uint8_t{0});
        facing.render_texture_flat_shaded(screen, threes, {}, shades);
        CHECK(std::ranges::count(screen, std::uint8_t{(3 * 128 + 127) % 251}) > 1000);
        CHECK(std::ranges::count(screen, std::uint8_t{(3 * 128 + 128) % 251}) == 0);

        // maps of other sizes are refused before anything is drawn, as for a model of no face
        demoscene::retro_model none = demoscene::retro_model::load("v 0 0 0\n");
        const std::vector <std::uint8_t> table(4096);
        const std::span <const std::uint8_t> part = std::span(map).first(100);
        CHECK_THROWS_AS(none.render_texture_table(screen, part, {}, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_table(screen, map, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_flat_shaded(screen, part, {}, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_gouraud(screen, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_environment(screen, map, map, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_environment(screen, {}, {}), std::invalid_argument);
        CHECK_THROWS_AS(none.render_environment(screen, map, part), std::invalid_argument);
        CHECK_NOTHROW(none.render_texture_environment(screen, map, {}, {}, table));
    }
}
namespace {

/// A dweet that runs what a test gives it, and opens the dwitter base to the test.
class probe_dweet final : public demoscene::dwitter_program {
public:
    using dwitter_program::R;
    using dwitter_program::to_int;
    using dwitter_program::to_u8;

    /// fill_rect on a canvas @p canvas_width wide, in @p style.
    void rect(float x, float y, float w, float h, std::uint8_t style = 255, int canvas_width = 1920) {
        c.width = canvas_width;
        fill_style = style;
        fill_rect(x, y, w, h);
    }
    [[nodiscard]] std::span <std::uint8_t> screen() noexcept { return backbuffer(); }
    [[nodiscard]] float arf_value() const noexcept { return arf; }

    std::function <void(probe_dweet&)> draw;
    std::vector <float> times;

private:
    void dweet(float t) override {
        times.push_back(t);
        if (draw) {
            draw(*this);
        }
    }
};

/// The columns of row @p y of @p screen in @p color.
std::vector <int> columns_in(std::span <const std::uint8_t> screen, int y, std::uint8_t color) {
    std::vector <int> xs;
    for (int x = 0; x < 320; ++x) {
        if (screen[static_cast <std::size_t>(y * 320 + x)] == color) {
            xs.push_back(x);
        }
    }
    return xs;
}

} // namespace

TEST_SUITE("demoscene::dwitter") {
    using frames_card::check_frames;
    using frames_card::make_variant;

    // The hashes are of Turpeau's dwitter sample's frames, built from his source on a fixed clock
    // of 70 Hz, its dweet chosen from the start; none is a black screen.
    TEST_CASE("each dweet draws what the sample drew from its start") {
        struct dweet_frames {
            int variant;
            std::array <frames_card::frame_hash, 3> frames;
        };
        const std::array <dweet_frames, 27> dweets{{
            {0, {{{1, 0x63a4dbe6}, {150, 0x8112244d}, {299, 0x27ce2b4e}}}},  // u26
            {1, {{{1, 0xdd7e456c}, {150, 0xcc486c32}, {299, 0x2c7e3d6e}}}},  // u00
            {2, {{{1, 0xca20cc40}, {150, 0x62c23844}, {299, 0xbb207915}}}},  // u01
            {3, {{{1, 0x96bdd4da}, {150, 0x253435cc}, {299, 0xf23955be}}}},  // u02
            {4, {{{1, 0xa3dabc05}, {150, 0xa9590430}, {299, 0xfe3979c9}}}},  // u03
            {5, {{{1, 0x8e1695c5}, {150, 0xe75ba003}, {299, 0xe7272afb}}}},  // u04
            {6, {{{1, 0x7c0c875f}, {150, 0x98f57c45}, {299, 0xfa3fa1e7}}}},  // u05
            {7, {{{1, 0xe884519d}, {150, 0x8105b93f}, {299, 0xf273b74f}}}},  // u06
            {8, {{{1, 0x6f405ae6}, {150, 0x321d8653}, {299, 0x3611bc76}}}},  // u07
            {9, {{{1, 0x5373646a}, {150, 0x3be8cfb4}, {299, 0x26b5a179}}}},  // u08
            {10, {{{1, 0x6030ed53}, {150, 0x64812d00}, {299, 0xc38e3011}}}},  // u09
            {11, {{{1, 0x326b29a4}, {150, 0x3033d268}, {299, 0x6bfe81da}}}},  // u10
            {12, {{{1, 0x6f5c5177}, {150, 0x7935ba8b}, {299, 0x7e34dd6f}}}},  // u11
            {13, {{{1, 0xfe24602c}, {150, 0x45ddd113}, {299, 0x6a25524b}}}},  // u12
            {14, {{{1, 0x42be4871}, {150, 0xf1e11e29}, {299, 0x9f7bf459}}}},  // u13
            {15, {{{1, 0xf3d2c6fb}, {150, 0xd9634cdc}, {299, 0x0556e094}}}},  // u14
            {16, {{{1, 0x3e25a32a}, {150, 0x560dcfc1}, {299, 0x21d5c99a}}}},  // u15
            {17, {{{1, 0xd85c1955}, {150, 0xb439e550}, {299, 0x120a9759}}}},  // uu16
            {18, {{{1, 0xa5854aba}, {150, 0x52ba3290}, {299, 0x9f7460c6}}}},  // u17
            {19, {{{1, 0xa4882ed5}, {150, 0x9737544b}, {299, 0x87f128a4}}}},  // u18
            {20, {{{1, 0xa132fc4c}, {150, 0xf4de350a}, {299, 0x35798220}}}},  // u19
            {21, {{{1, 0x5d4a9d76}, {150, 0xeab8e489}, {299, 0x7d675f5e}}}},  // u20
            {22, {{{1, 0x265bd7b9}, {150, 0x15e98b59}, {299, 0x19801518}}}},  // u21
            {23, {{{1, 0x97d6319a}, {150, 0x067d8fe8}, {299, 0xbb183b2d}}}},  // u22
            {24, {{{36, 0x8fb58093}, {150, 0xafd7d3ee}, {271, 0xb1d189bd}}}},  // u23
            {25, {{{1, 0x1534bded}, {150, 0x19106c77}, {299, 0x75b437f7}}}},  // u24
            {26, {{{1, 0xcd24248c}, {150, 0x4035554d}, {299, 0xc6223866}}}},  // u25
        }};
        launcher_run run({});
        for (const dweet_frames& dweet : dweets) {
            CAPTURE(dweet.variant);
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(58, dweet.variant);
            check_frames(run, *effect, 70, {320, 200}, {}, {dweet.frames.begin(), dweet.frames.end()});
        }
        // u13's second ball starts over where t mod 12 does, 12 seconds in
        const std::unique_ptr <demoscene::effect_base> u13 = make_variant(58, 14);
        check_frames(run, *u13, 70, {320, 200}, {}, {{850, 0xfa4e5689}});
    }

    TEST_CASE("Space shows the 27 dweets in the sample's order, each its own description") {
        launcher_run run({});
        const std::size_t formulas = frames_card::check_variants(
            58, {"dwitter u26", "dwitter u00", "dwitter u01", "dwitter u02", "dwitter u03", "dwitter u04",
                 "dwitter u05", "dwitter u06", "dwitter u07", "dwitter u08", "dwitter u09", "dwitter u10",
                 "dwitter u11", "dwitter u12", "dwitter u13", "dwitter u14", "dwitter u15", "dwitter uu16",
                 "dwitter u17", "dwitter u18", "dwitter u19", "dwitter u20", "dwitter u21", "dwitter u22",
                 "dwitter u23", "dwitter u24", "dwitter u25"});
        CHECK(formulas == 27);
    }

    TEST_CASE("the dwitter base converts as x86 does and fills the canvas's rectangles as the sample's fillRect") {
        // in constant expressions, where a conversion past an int's range would not compile
        static_assert(probe_dweet::to_int(2147483648.0) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(-2147483649.0) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(std::numeric_limits <double>::infinity()) == -2147483647 - 1);
        static_assert(probe_dweet::to_int(std::numeric_limits <double>::quiet_NaN()) == -2147483647 - 1);
        static_assert(probe_dweet::to_u8(1e10 + 7) == 0);
        CHECK(probe_dweet::to_int(-1.5) == -1);
        CHECK(probe_dweet::to_int(2147483647.0) == 2147483647);
        CHECK(probe_dweet::to_int(-2147483648.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(2147483648.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(-2147483649.0) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(std::numeric_limits <double>::infinity()) == -2147483647 - 1);
        CHECK(probe_dweet::to_int(std::numeric_limits <double>::quiet_NaN()) == -2147483647 - 1);
        CHECK(probe_dweet::to_u8(300.7) == 44);
        CHECK(probe_dweet::to_u8(-1.5) == 255);
        CHECK(probe_dweet::to_u8(1e10) == 0);
        CHECK(probe_dweet::to_u8(1e10 + 7) == 0);           // the low byte of -2147483648, not of 1e10 + 7
        CHECK(probe_dweet::R(261.9) == 5);

        probe_dweet dweet;
        CHECK(dweet.arf_value() == doctest::Approx(10.0 / 9.0));
        const std::span <std::uint8_t> screen = dweet.screen();
        // 1920 wide: a sixth of a pixel a unit; under a pixel both ways, one pixel
        dweet.rect(60, 60, 5, 5, 7);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 1);
        CHECK(screen[10 * 320 + 10] == 7);
        // a rectangle at least a pixel each way: from x1 to the pixel before x2, a row each
        dweet.rect(60, 120, 30, 5, 8);
        CHECK(columns_in(screen, 20, 8) == std::vector <int>{10, 11, 12, 13, 14});
        CHECK(std::ranges::count(screen, std::uint8_t{8}) == 5);
        // a negative side is a pixel
        dweet.rect(600, 600, -30, 12, 9);
        CHECK(columns_in(screen, 100, 9) == std::vector <int>{100});
        CHECK(columns_in(screen, 101, 9) == std::vector <int>{100});
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 2);
        // clipped short of the last column and row, as DrawRectangle_c holds its corners
        dweet.rect(1800, 1100, 600, 600, 10);
        CHECK(columns_in(screen, 183, 10).size() == 19);
        CHECK(columns_in(screen, 183, 10).front() == 300);
        CHECK(screen[183 * 320 + 319] == 0);
        CHECK(screen[199 * 320 + 310] == 0);
        CHECK(screen[198 * 320 + 310] == 10);
        CHECK(std::ranges::count(screen, std::uint8_t{10}) == 19 * 16);
        // off the screen, or at no number, nothing
        dweet.rect(1920, 60, 300, 300, 11);
        dweet.rect(60, 1200, 300, 300, 11);
        dweet.rect(-600, 60, 300, 300, 11);
        dweet.rect(60, 1300, 300, 300, 11);
        dweet.rect(std::numeric_limits <float>::quiet_NaN(), 60, 300, 300, 11);
        dweet.rect(60, std::numeric_limits <float>::infinity(), 300, 300, 11);
        CHECK(std::ranges::count(screen, std::uint8_t{11}) == 0);
        // a side of no number: its far corner's int is -2147483648, so the corners swap and the
        // rectangle runs from the screen's edge to the near corner
        dweet.rect(60, 900, std::numeric_limits <float>::quiet_NaN(), 30, 13);
        CHECK(columns_in(screen, 150, 13) == std::vector <int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
        CHECK(std::ranges::count(screen, std::uint8_t{13}) == 50);
        dweet.rect(900, 60, 30, std::numeric_limits <float>::quiet_NaN(), 14);
        CHECK(columns_in(screen, 0, 14) == std::vector <int>{150, 151, 152, 153, 154});
        CHECK(columns_in(screen, 9, 14) == std::vector <int>{150, 151, 152, 153, 154});
        CHECK(std::ranges::count(screen, std::uint8_t{14}) == 50);
        // a narrower canvas draws larger: 200 wide, 1.6 pixels a unit
        dweet.rect(10, 10, 5, 1, 12, 200);
        CHECK(columns_in(screen, 16, 12) == std::vector <int>{16, 17, 18, 19, 20, 21, 22, 23});
        CHECK(std::ranges::count(screen, std::uint8_t{12}) == 8);

        // a frame clears the screen, then runs the dweet at the frame's time in seconds
        launcher_run run({});
        dweet.draw = [](probe_dweet& d) { d.rect(0, 0, 60, 60, 255); };
        step(dweet, 1.5f / 70.0f);
        step(dweet, 1.0f / 70.0f);
        step(dweet, 1.0f / 70.0f);
        CHECK(dweet.times == std::vector <float>{0.0f, 0.014f, 0.028f});
        CHECK(std::ranges::count(screen, std::uint8_t{255}) == 100);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200 - 100);
        const std::vector <neutrino::color> px = drawn(run, dweet, {320, 200});
        CHECK(px[0].r == 255);
        CHECK(px[0].g == 255);
        CHECK(px[0].b == 255);
        CHECK(px[320 * 200 - 1].r == 0);
    }
}
TEST_SUITE("demoscene::merge pass") {
    using solids_card::lit_of;
    using frames_card::check_frames;
    using frames_card::make_variant;

    TEST_CASE("Space cycles each merged card's programs, each with its formula and description") {
        launcher_run run({});
        using frames_card::check_variants;
        CHECK(check_variants(1, {"WORMHOLE:", "WORMHOL1:", "wormhole.cpp:"}) == 3);
        CHECK(check_variants(4, {"SHADEBOB:", "dottorus2.cpp:"}) == 2);
        CHECK(check_variants(6, {"STARS:", "ROT2:", "3D_STARS:", "stars.cpp:", "stars3.cpp:", "starfld:"}) == 6);
        CHECK(check_variants(10, {"SCR_DYPP:", "DYCP:", "SCR_SIN:", "GRAPHSCR:", "VGASCROL:", "SCR_VGA:"}) == 6);
        CHECK(check_variants(11, {"FRACTAL3:", "FRACZOOM:", "mandelbrot.cpp:"}) == 3);
        CHECK(check_variants(14, {"FADEPLOT:", "PLOT:", "DOTS3:", "linedance2.cpp:", "lissajou:"}) == 5);
        CHECK(check_variants(17, {"BOUNCE:", "bball:"}) == 2);
        CHECK(check_variants(26, {"rototunnel.cpp:", "wormhole:"}) == 2);
        CHECK(check_variants(31, {"SPRITES2:", "SPRITES:", "SPRITES1:", "SPRITES3:", "bobs:"}) == 5);
        CHECK(check_variants(40, {"STRSCR:", "EFFECT4:", "The gallery's own STRSCR:", "EFFECT2:", "STRETCH:",
                                  "SCR_UP:"}) == 6);
        CHECK(check_variants(41, {"The gallery's own:", "glenzcube.cpp:", "glenzshadedcube.cpp:"}) == 3);
        CHECK(check_variants(42, {"The gallery's own:", "plasmacube.cpp:", "scrollercube.cpp:", "3D_TMAP3:"}) == 4);
        CHECK(check_variants(44, {"The gallery's own:", "dotflag.cpp:", "EFFECT:"}) == 3);
    }

    // The hashes are of the programs' frames in a reference run, with the keys pressed at the same
    // frames: Bas's built with BP7 and his units, run in an emulated PC, from the frame each
    // started at; Gardhage's built from his source on a fixed clock of 60 Hz; Turpeau's built
    // from his source on a fixed clock of 70 Hz. FRACZOOM drew as fast as the PC went; here it
    // draws a column a retrace, so its playback is checked. EFFECT2's passes and EFFECT4's steps
    // are the emulated PC's pictures, in their order, where each comes here. 3D_TMAP3's,
    // BIGSCROL's, SMTSCR's and SCRBUMP's hashes are the port's own, whose frames were checked
    // against the program's polygon calls and against the emulated PC's text screen.
    TEST_CASE("WORMHOL1 and wormhole.cpp draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(1, 1);  // WORMHOL1
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xafefecef}, {100, 0xe466bdb5}, {199, 0xe22fc380}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(1, 2);  // wormhole.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x01729ec9}, {300, 0x1ab4a694}, {599, 0x02a56d76}});
        }
    }

    TEST_CASE("dottorus2.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(4, 1);  // dottorus2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x1f5383d7}, {300, 0xfb8e222a}, {599, 0x696a6598}});
        }
    }

    TEST_CASE("PLASMA3, PLASMAT, plasma2.cpp and plasma draw what their programs drew; V changes plasma's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 3);  // PLASMA3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x3d6afa59}, {250, 0xc17c2dc5}, {492, 0xbeb15629}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 4);  // PLASMAT
            check_frames(run, *effect, 70, {256, 256}, {}, {{1, 0x59b5ec8d}, {140, 0x53073441}, {278, 0xeeddade5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 5);  // plasma2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x3ae9aeb4}, {300, 0x12cd1dbf}, {599, 0x96eb5f0f}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(5, 6);  // plasma
            check_frames(run, *effect, 70, {320, 200}, {{600, neutrino::key::v}, {1200, neutrino::key::v},
                          {1800, neutrino::key::v}},
                         {{300, 0xeaa54708}, {900, 0x507af3f3}, {1500, 0xe10603d0}, {2399, 0xa38f396e}});
        }
    }

    TEST_CASE("ROT2, 3D_STARS, stars.cpp, stars3.cpp and starfld draw what their programs drew; T changes starfld's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 1);  // ROT2
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x0b97abbf}, {450, 0xfe8452b7}, {892, 0x166f2285}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 2);  // 3D_STARS
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xfca718b0}, {300, 0x3aeec467}, {599, 0x663635b3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 3);  // stars.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x0d329285}, {300, 0xf20abdd5}, {599, 0x0c7923e5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 4);  // stars3.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xbe6d786d}, {300, 0x582a5c15}, {599, 0x7ca348a5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(6, 5);  // starfld
            check_frames(run, *effect, 70, {320, 200}, {{600, neutrino::key::t}, {1200, neutrino::key::t},
                          {1800, neutrino::key::t}},
                         {{300, 0xa5240933}, {900, 0xf7c1178f}, {1500, 0x6bde08f7}, {1999, 0x2c5572fb}});
        }
    }

    TEST_CASE("firelogo.cpp, fire.cpp and fire draw what their programs drew; A changes fire's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 2);  // firelogo.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x5c740855}, {300, 0xf7afc4c3}, {599, 0x3b2f59de}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 3);  // fire.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xb16eb56d}, {300, 0xffb6b261}, {599, 0xf774611f}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 4);  // fire
            check_frames(run, *effect, 70, {320, 200}, {{700, neutrino::key::a}},
                         {{350, 0x9ab133a4}, {1399, 0xba9453d4}});
        }
    }

    TEST_CASE("COPPER, COPPER2, COPPER3 and COPPER4 draw what their programs drew; T moves to the next") {
        launcher_run run({});
        // COPPER's three were checked scanline by scanline against the colours the emulated PC's
        // DAC took; these are the port's frames
        const std::array <std::array <frames_card::frame_hash, 2>, 3> coppers{{
            {{{1, 0xc03fd3e5}, {90, 0x81756cc5}}},
            {{{1, 0x3e08e55d}, {90, 0x0f06e4c5}}},
            {{{1, 0x94843c25}, {90, 0xbb59d3c5}}},
        }};
        for (std::size_t program = 0; program < coppers.size(); ++program) {
            CAPTURE(program);
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 1);  // COPPER
            for (std::size_t i = 0; i < program; ++i) {
                step(*effect, 0.0f, neutrino::key::t);
            }
            check_frames(run, *effect, 70, {640, 400}, {}, {coppers[program].begin(), coppers[program].end()});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(9, 2);  // COPPER4
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x82b39363}, {12, 0x82b39363}, {22, 0x82b39363}});
        }
    }

    TEST_CASE("DYCP, SCR_SIN, GRAPHSCR, VGASCROL and SCR_VGA draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 1);  // DYCP
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xe21c5aa7}, {350, 0x1ae89dc7}, {692, 0x877c0b17}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 2);  // SCR_SIN
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf5caf5c5}, {600, 0x948bfce6}, {1199, 0x1b10d594}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 3);  // GRAPHSCR
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x01ea0a5d}, {300, 0x341649c5}, {592, 0x2cd8951b}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 4);  // VGASCROL
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x98a0e1f5}, {300, 0x9af991b8}, {592, 0x70f4def0}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(10, 5);  // SCR_VGA
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf5caf5c5}, {450, 0xce462fe4}, {899, 0x1991caf5}});
        }
    }

    TEST_CASE("FRACZOOM plays its program's six pictures back and forth; mandelbrot.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(11, 1);  // FRACZOOM
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{1921, 0xe0c3ace3}, {1925, 0xdb7bcf9f}, {1926, 0x0a8344c5}, {1931, 0xe0c3ace3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(11, 2);  // mandelbrot.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x20c16c0d}, {150, 0xaf803b04}, {299, 0xc29d80f6}});
        }
    }

    TEST_CASE("PLOT, DOTS3, linedance2.cpp and lissajou draw what their programs drew; K, A and Enter work lissajou") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 1);  // PLOT
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xf135f18a}, {350, 0x33b77416}, {692, 0xd6e4c54b}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 2);  // DOTS3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xd60802b9}, {200, 0xfa575e71}, {399, 0x285404f3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 3);  // linedance2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x6669d665}, {300, 0x2f983dc5}, {599, 0xc52e7f09}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(14, 4);  // lissajou
            check_frames(run, *effect, 70, {320, 200}, {{300, neutrino::key::k}, {600, neutrino::key::k},
                          {900, neutrino::key::k}, {1200, neutrino::key::k}, {1500, neutrino::key::k},
                          {1800, neutrino::key::k}, {2000, neutrino::key::a}, {2100, neutrino::key::return_key},
                          {2200, neutrino::key::a}, {2300, neutrino::key::k}},
                         {{250, 0x3f3afe0d}, {550, 0x8f231186}, {850, 0x8ff2db92}, {1150, 0x4b13b071},
                          {1450, 0x19d15cbc}, {1750, 0x202e1100}, {2050, 0x020b454a}, {2150, 0x2dffd6f9},
                          {2250, 0x2eee9f7f}, {2399, 0xb3888e66}});
        }
    }

    TEST_CASE("bball draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(17, 1);  // bball
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x442c109e}, {700, 0xc6bb58dc}, {1399, 0x85d40f3a}});
        }
    }

    TEST_CASE("twister2.cpp and twister draw what their programs drew; T changes twister's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(19, 2);  // twister2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x05791877}, {300, 0x60fa7c79}, {599, 0xbb8f920b}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(19, 3);  // twister
            check_frames(run, *effect, 70, {320, 200}, {{800, neutrino::key::t}, {1600, neutrino::key::t}},
                         {{400, 0x60f548be}, {1200, 0x89b9efdf}, {2399, 0x4a014fe7}});
        }
    }

    TEST_CASE("metaballs2.cpp and metaball draw what their programs drew; T and L change metaball's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(23, 2);  // metaballs2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xea0692e8}, {300, 0x8e9c235a}, {599, 0xefdd5ef7}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(23, 3);  // metaball
            check_frames(run, *effect, 70, {320, 200}, {{200, neutrino::key::t}, {300, neutrino::key::t},
                          {400, neutrino::key::t}, {500, neutrino::key::l}, {600, neutrino::key::t},
                          {700, neutrino::key::l}, {800, neutrino::key::t}, {900, neutrino::key::t},
                          {1000, neutrino::key::l}},
                         {{150, 0x612607af}, {250, 0x7563f7e4}, {350, 0xd518d1b3}, {450, 0x1e0af6ac}, {550, 0xe9ec9c25},
                          {650, 0xb43d8c1e}, {750, 0xd6be4709}, {850, 0x905d02ee}, {950, 0xbf694975},
                          {1199, 0xd2d54977}});
        }
    }

    TEST_CASE("wormhole draws what its program drew; M changes its") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(26, 1);  // wormhole
            check_frames(run, *effect, 70, {320, 200}, {{1000, neutrino::key::m}, {1100, neutrino::key::m}},
                         {{500, 0x55ca7ee3}, {1050, 0xf0082109}, {1599, 0x84623b4d}});
        }
    }

    TEST_CASE("SPRITES, SPRITES1, SPRITES3 and bobs draw what their programs drew; R starts bobs again") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 1);  // SPRITES
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xe4cd8592}, {300, 0x00969b51}, {592, 0x8a25efe5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 2);  // SPRITES1
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x97264371}, {300, 0x5dc83b51}, {599, 0x6b391df3}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 3);  // SPRITES3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x57322246}, {300, 0x3a61ed0a}, {599, 0x67088211}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(31, 4);  // bobs
            check_frames(run, *effect, 70, {320, 200}, {{1200, neutrino::key::r}},
                         {{600, 0x909deb66}, {1300, 0x05b2a007}, {1399, 0x3eeb191c}});
        }
    }

    TEST_CASE("EFFECT4, EFFECT2, STRETCH and SCR_UP draw their programs' pictures") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 1);  // EFFECT4
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{0, 0xa30a6d22}, {92, 0x52a6af84}, {112, 0x4194be8a}, {132, 0xd42c7d14}, {156, 0x55e40280},
                          {192, 0x5b62a0dc}, {196, 0x2051199c}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 3);  // EFFECT2
            check_frames(run, *effect, 70, {320, 200}, {},
                         {{89, 0x71feea2c}, {200, 0x8d65f539}, {400, 0x755a27c3}, {568, 0xf5caf5c5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 4);  // STRETCH
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0xa1f641d5}, {250, 0x6deb7ad9}, {492, 0xd11afe4d}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(40, 5);  // SCR_UP
            // from frame 400 on, the port's own: the reference run drew the BIOS font's 'S' the engine
            // had then, not IBM's; the port reads the glyphs as the program did
            check_frames(run, *effect, 70, {256, 256}, {}, {{1, 0x795a70ab}, {400, 0x0a2eabc8}, {799, 0xe97586db}});
        }
    }

    TEST_CASE("glenzcube.cpp and glenzshadedcube.cpp draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(41, 1);  // glenzcube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xae4c86dd}, {200, 0x32b64805}, {399, 0x41d3bbc5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(41, 2);  // glenzshadedcube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x4af18681}, {300, 0x16c18917}, {599, 0xda9077c2}});
        }
    }

    TEST_CASE("plasmacube.cpp, scrollercube.cpp and 3D_TMAP3 draw what their programs drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 1);  // plasmacube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x159831e5}, {300, 0xcb45e651}, {599, 0x83cc55f5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 2);  // scrollercube.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xa6a75c1f}, {300, 0x57c2554f}, {599, 0x60e6c7bf}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(42, 3);  // 3D_TMAP3
            check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x26170fe0}, {55, 0x315aca24}, {109, 0xd5225621}});
        }
    }

    TEST_CASE("dotflag.cpp draws what its program drew") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(44, 1);  // dotflag.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x124e1141}, {200, 0xa50cf16f}, {399, 0x238f7ec3}});
        }
    }

    TEST_CASE("BIGSCROL, SMTSCR and SCRBUMP show what their programs showed on the VGA's text screen") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 5);  // BIGSCROL
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0xcb55fdc5}, {120, 0xc9b0afc5}, {249, 0xe45e1bc5}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 7);  // SMTSCR
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0xab6de95d}, {140, 0x6a193f3d}, {289, 0x84b476fd}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(48, 8);  // SCRBUMP
            check_frames(run, *effect, 70, {640, 400}, {}, {{1, 0x346fe5a6}, {140, 0x5b1c90ce}, {289, 0xc1bc1290}});
        }
    }

    TEST_CASE("RETRO's texture fill draws what the library's drew, its coordinates held to the texture") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> texture(256 * 256);
        for (std::size_t v = 0; v < 256; ++v) {
            for (std::size_t u = 0; u < 256; ++u) {
                texture[v * 256 + u] = static_cast <std::uint8_t>(1 + (u + 3 * v) % 200);
            }
        }
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> mapped{{{.x = 40.3f, .y = 20.6f, .u = 10.5f, .v = 4.2f},
                                                    {.x = 47.8f, .y = 23.1f, .u = 30.2f, .v = 8.9f},
                                                    {.x = 42.1f, .y = 27.4f, .u = 14.7f, .v = 25.3f}}};
        demoscene::retro_poly::draw_texmap_polygon(screen, mapped, texture);
        const std::vector <std::array <int, 3>> texmap{
            {40, 21, 33}, {41, 21, 32}, {42, 21, 35}, {40, 22, 42}, {41, 22, 42}, {42, 22, 45}, {43, 22, 47},
            {44, 22, 47}, {45, 22, 50}, {41, 23, 52}, {42, 23, 52}, {43, 23, 54}, {44, 23, 54}, {45, 23, 53},
            {46, 23, 56}, {41, 24, 61}, {42, 24, 61}, {43, 24, 64}, {44, 24, 63}, {45, 24, 63}, {41, 25, 71},
            {42, 25, 71}, {43, 25, 70}, {44, 25, 73}, {41, 26, 81}, {42, 26, 80}};
        CHECK(lit_of(screen) == texmap);

        // past the texture's edges: held to 0 and 255
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 3> outside{{{.x = 100.2f, .y = 60.4f, .u = -20.0f, .v = 250.0f},
                                                     {.x = 106.9f, .y = 61.8f, .u = 270.0f, .v = 262.0f},
                                                     {.x = 101.6f, .y = 65.3f, .u = 120.0f, .v = -9.0f}}};
        demoscene::retro_poly::draw_texmap_polygon(screen, outside, texture);
        const std::vector <std::array <int, 3>> held{
            {100, 61, 200}, {101, 61, 71}, {102, 61, 142}, {103, 61, 12}, {104, 61, 83}, {105, 61, 154},
            {100, 62, 70}, {101, 62, 138}, {102, 62, 3}, {103, 62, 71}, {104, 62, 139}, {101, 63, 139},
            {102, 63, 199}, {101, 64, 9}};
        CHECK(lit_of(screen) == held);

        // texel + colour on a texture of any width: with the colour 0, the 256-wide fill's pixels
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, mapped, texture, 256);
        CHECK(lit_of(screen) == texmap);
        std::ranges::fill(screen, std::uint8_t{0});
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, outside, texture, 256);
        CHECK(lit_of(screen) == held);

        CHECK_THROWS_AS(demoscene::retro_poly::draw_texmap_polygon(screen, mapped, std::span(texture).first(65535)),
                        std::invalid_argument);
    }

    TEST_CASE("the Gouraud texture fill adds the colour stepped across to each texel, round 256") {
        using demoscene::retro_poly::polygon_point;
        // a 10x4 texture: 250 on its top row, its column number below
        constexpr int width = 10;
        std::vector <std::uint8_t> texture(width * 4, 0);
        for (std::size_t i = 0; i < texture.size(); ++i) {
            texture[i] = i < width ? std::uint8_t{250} : static_cast <std::uint8_t>(i % width);
        }
        std::vector <std::uint8_t> screen(320 * 200, 0);
        // the top row at colour 10: 250 + 10 is 4
        const std::array <polygon_point, 4> top{{{.x = 20, .y = 10, .c = 10, .u = 0, .v = 0},
                                                 {.x = 24, .y = 10, .c = 10, .u = 4, .v = 0},
                                                 {.x = 24, .y = 12, .c = 10, .u = 4, .v = 0},
                                                 {.x = 20, .y = 12, .c = 10, .u = 0, .v = 0}}};
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, top, texture, width);
        CHECK(std::ranges::count(screen, std::uint8_t{4}) == 8);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 200 - 8);

        // rows past the texture's: held to its last, the column plus the colour 5
        std::ranges::fill(screen, std::uint8_t{0});
        const std::array <polygon_point, 4> below{{{.x = 20, .y = 10, .c = 5, .u = 0, .v = 30},
                                                   {.x = 24, .y = 10, .c = 5, .u = 4, .v = 30},
                                                   {.x = 24, .y = 11, .c = 5, .u = 4, .v = 30},
                                                   {.x = 20, .y = 11, .c = 5, .u = 0, .v = 30}}};
        demoscene::retro_poly::draw_gouraud_texture_polygon(screen, below, texture, width);
        const std::vector <std::array <int, 3>> columns{{20, 10, 5}, {21, 10, 6}, {22, 10, 7}, {23, 10, 8}};
        CHECK(lit_of(screen) == columns);

        // a coordinate of the texture's width, or its height, exactly: held to its last
        // column, and row
        for (const auto& [u, v, texel] : {std::array {10, 1, 9}, std::array {3, 4, 3}}) {
            CAPTURE(u);
            CAPTURE(v);
            std::ranges::fill(screen, std::uint8_t{0});
            const auto fu = static_cast <float>(u);
            const auto fv = static_cast <float>(v);
            const std::array <polygon_point, 4> edge{{{.x = 20, .y = 10, .c = 0, .u = fu, .v = fv},
                                                      {.x = 24, .y = 10, .c = 0, .u = fu, .v = fv},
                                                      {.x = 24, .y = 11, .c = 0, .u = fu, .v = fv},
                                                      {.x = 20, .y = 11, .c = 0, .u = fu, .v = fv}}};
            demoscene::retro_poly::draw_gouraud_texture_polygon(screen, edge, texture, width);
            CHECK(std::ranges::count(screen, static_cast <std::uint8_t>(texel)) == 4);
        }

        CHECK_THROWS_AS(demoscene::retro_poly::draw_gouraud_texture_polygon(screen, top, texture, 0),
                        std::invalid_argument);
        CHECK_THROWS_AS(demoscene::retro_poly::draw_gouraud_texture_polygon(
                            screen, top, std::span(texture).first(width - 1), width),
                        std::invalid_argument);
    }

    TEST_CASE("RETRO's glenz fill adds its colour to what is under it, as the library's did, round 256") {
        using demoscene::retro_poly::polygon_point;
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::array <polygon_point, 3> a{{{.x = 10.2f, .y = 10.3f}, {.x = 16.8f, .y = 11.1f},
                                               {.x = 12.4f, .y = 15.7f}}};
        const std::array <polygon_point, 3> b{{{.x = 12.6f, .y = 11.2f}, {.x = 18.1f, .y = 13.4f},
                                               {.x = 13.3f, .y = 16.9f}}};
        demoscene::retro_poly::draw_glenz_polygon(screen, a, 100);
        demoscene::retro_poly::draw_glenz_polygon(screen, b, 200);
        const std::vector <std::array <int, 3>> glenz{
            {10, 11, 100}, {11, 11, 100}, {12, 11, 100}, {13, 11, 100}, {14, 11, 100}, {15, 11, 100},
            {11, 12, 100}, {12, 12, 44}, {13, 12, 44}, {14, 12, 44}, {11, 13, 100}, {12, 13, 44},
            {13, 13, 44}, {14, 13, 200}, {15, 13, 200}, {16, 13, 200}, {17, 13, 200}, {11, 14, 100},
            {12, 14, 44}, {13, 14, 200}, {14, 14, 200}, {15, 14, 200}, {13, 15, 200}, {14, 15, 200}};
        CHECK(lit_of(screen) == glenz);
    }

    TEST_CASE("RETRO's line on a screen of another size draws the library's pixels on it, and no others") {
        // lines off the right and the bottom of a 60x10 screen: what the 320x240 one gets there
        const std::array <std::array <int, 4>, 3> lines{{{55, 2, 64, 5}, {3, 8, 3, 14}, {-2, 0, 70, 9}}};
        std::vector <std::uint8_t> small(60 * 10, 0);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        std::uint8_t color = 1;
        for (const auto& [x1, y1, x2, y2] : lines) {
            demoscene::retro_gfx::draw_line(small, x1, y1, x2, y2, color, 60, 10);
            demoscene::retro_gfx::draw_line(screen, x1, y1, x2, y2, color);
            ++color;
        }
        int lit = 0;
        for (std::size_t y = 0; y < 10; ++y) {
            for (std::size_t x = 0; x < 60; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(small[y * 60 + x] == screen[y * 320 + x]);
                lit += small[y * 60 + x] != 0 ? 1 : 0;
            }
        }
        CHECK(lit > 20);
        CHECK_THROWS_AS(demoscene::retro_gfx::draw_line(small, 0, 0, 1, 1, 1, 60, 11), std::invalid_argument);
    }

    TEST_CASE("RETRO's OBJ loader reads texture coordinates 256 times over; the texture fill uses them") {
        const demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 2 0 0\nv 0 3 0\nvt 0.5 0.25\nvt 1\nvt\nf 1/1/1 2/2/1 3/3/1\n");
        REQUIRE(model.uvs().size() == 3);
        CHECK(model.uvs()[0].u == 128.0f);
        CHECK(model.uvs()[0].v == 64.0f);
        CHECK(model.uvs()[1].u == 256.0f);
        CHECK(model.uvs()[1].v == 0.0f);
        CHECK(model.uvs()[2].u == 0.0f);
        REQUIRE(model.faces().size() == 1);
        CHECK(model.faces()[0].uv == std::array <int, 5>{0, 1, 2, 0, 0});
        CHECK_THROWS_AS((void) demoscene::retro_model::load("vt nan 0\n"), std::invalid_argument);
        // a texture of the wrong size, whether or not a face is drawn
        demoscene::retro_model empty = demoscene::retro_model::load("");
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::vector <std::uint8_t> texture(256 * 255, 1);
        CHECK_THROWS_AS(empty.render_texture(screen, texture), std::invalid_argument);
    }

    TEST_CASE("pascal_bytes reads a typed constant's bytes, decimal and $-hexadecimal, past comments in braces") {
        const auto bytes = [](std::string_view text) {
            return std::span(reinterpret_cast <const std::uint8_t*>(text.data()), text.size());
        };
        constexpr std::string_view source =
            "const\n  picture : array[0..3] of byte = (\n  1, $0A, {9, 8} 255,\n  $fF);\n"
            "  spic:array[0..1] of byte=(2,3);\n  pic2 : byte = 4;\n";
        CHECK(demoscene::pascal_bytes(bytes(source), "picture") == std::vector <std::uint8_t>{1, 10, 255, 255});
        CHECK(demoscene::pascal_bytes(bytes(source), "spic") == std::vector <std::uint8_t>{2, 3});
        // within another name, or not before a colon: not the constant
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes(source), "pic"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : byte = 4;"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 256);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1 2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1,,2);"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = ();"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, 2"), "a"), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::pascal_bytes(bytes("a : t = (1, {2"), "a"), std::runtime_error);
        // the logo STRETCH includes: its 157x41 pixels and 256 colours
        CHECK(demoscene::explorer_logo().width == 157);
        CHECK(demoscene::explorer_logo().height == 41);
        CHECK(demoscene::explorer_logo().pixels.size() == 157u * 41u);
    }

    TEST_CASE("the maximum scan line shows each row of the virtual screen on that many scanlines plus one") {
        launcher_run run({});
        // rows red and white by turns
        class probe final : public demoscene::mode13h_program {
        public:
            explicit probe(int value) {
                set_dac(1, 63, 63, 63);
                set_dac(2, 63, 0, 0);
                set_max_scan_line(value);
            }

        private:
            void frame() override {
                const std::span <std::uint8_t> screen = virtual_screen();
                for (std::size_t i = 0; i < screen.size(); ++i) {
                    screen[i] = (i / 320) % 2 == 0 ? 2 : 1;
                }
            }
        };
        for (const int value : {1, 3, 7}) {
            CAPTURE(value);
            probe p(value);
            step(p, 1.0f / 70.0f, std::nullopt);
            const std::vector <neutrino::color> px = drawn(run, p, {320, 200});
            for (int y = 0; y < 200; ++y) {
                CAPTURE(y);
                // canvas row y: scanlines 2y and 2y + 1
                const bool red = (2 * y / (value + 1)) % 2 == 0;
                CHECK(px[static_cast <std::size_t>(y * 320 + 5)].g == (red ? 0 : 255));
            }
        }
        for (const int value : {-1, 0, 2, 32, 33}) {
            CAPTURE(value);
            CHECK_THROWS_AS((void) probe{value}, std::invalid_argument);
        }
    }
}
