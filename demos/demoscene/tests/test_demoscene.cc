//
// The demoscene gallery's launcher, run headless through its real SDL lifecycle: every effect
// opens, runs, and goes back to the cards on Escape; Tab and Backspace step between effects;
// every card's text has glyphs in the fonts that draw it. Also the emulated VGA text screen the
// text-mode scrollers draw on, the variants a card cycles, the scrollers' and the stretchers'
// keys, and the ports on the plasma, copper, spiral and metaballs cards against their programs
// written again here.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>
#include <effects.hh>
#include <effects/variants_effect.hh>
#include <effects/plasma/table_plasma.hh>
#include <effects/text_mode/retrace_scroller.hh>
#include <gallery_scene.hh>
#include <launcher.hh>
#include <retrace_clock.hh>
#include <retro_program.hh>
#include <retro_random.hh>
#include <text_mode_canvas.hh>
#include <neutrino/application.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/texture/screenshot.hh>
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
    TEST_CASE("every effect's card is registered, numbered 1 to 48 in order") {
        std::vector <int> numbers;
        for (const demoscene::effect_info* e : demoscene::all()) {
            numbers.push_back(e->number);
        }
        std::vector <int> expected;
        for (int n = 1; n <= 48; ++n) {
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
        CHECK(run.shown() == 48);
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
            CHECK(run.shown() == 46);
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
        CHECK(glyph_of(cga, 8, 0xB0) == bytes{0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44});
        CHECK(glyph_of(vga, 16, 'A') == bytes{0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE,
                                              0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0x80) == bytes{0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0,
                                               0xC0, 0xC2, 0x66, 0x3C, 0x18, 0x0C, 0x38, 0x00});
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
    TEST_CASE("Space cycles five scrollers in their programs' order; C switches TheDraw's raster bars") {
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
        CHECK(formulas.size() == 6);
        CHECK(descriptions.size() == 6);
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
    TEST_CASE("Space cycles STRSCR, EFFECT4 and the harmonic STRSCR; B switches the copper backdrop") {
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
        // EFFECT4's logo border is palette entry 255, which only it and the status line use.
        const auto logo_shown = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            for (std::size_t y = 0; y < rgb.height() * 188 / 200; ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb.pitch() + 3u * x];
                    if (p[0] == 255 && p[1] == 240 && p[2] == 160) {
                        return true;
                    }
                }
            }
            return false;
        };
        // The status line's text pixels, palette entry 255 too: which stretcher it names.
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
        const bool logo[] = {false, true, false, false, true};
        std::vector <std::vector <bool>> status;
        for (int i = 0; i < 5; ++i) {
            CAPTURE(i);
            if (i > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            CHECK(logo_shown() == logo[i]);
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
        CHECK(status[0] != status[1]);          // STRSCR, EFFECT4
        CHECK(status[0] != status[2]);          // STRSCR, harmonic
        CHECK(status[1] != status[2]);
        CHECK(status[3] == status[0]);          // around to STRSCR
        CHECK(status[4] == status[1]);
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
    TEST_CASE("Space cycles PLASMA1, PLASMA, PLASMA2 and the gallery's own, each with its formula and description") {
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
        for (const std::string_view program : {"PLASMA1:", "PLASMA:", "PLASMA2:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(plasmas->description().starts_with(program));
            check_glyphs(hud, plasmas->math_formula());
            check_glyphs(hud, plasmas->description());
            formulas.emplace(plasmas->math_formula());
            descriptions.emplace(plasmas->description());
            step(*plasmas, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 4);
        CHECK(descriptions.size() == 4);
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
    TEST_CASE("Space cycles COPPER5 and the gallery's own, each with its formula and description") {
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
        for (const std::string_view program : {"COPPER5:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(coppers->description().starts_with(program));
            check_glyphs(hud, coppers->math_formula());
            check_glyphs(hud, coppers->description());
            formulas.emplace(coppers->math_formula());
            descriptions.emplace(coppers->description());
            step(*coppers, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 2);
        CHECK(descriptions.size() == 2);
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
        run.press(SDL_SCANCODE_SPACE);          // the gallery's own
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
    TEST_CASE("Space cycles SPIRAL, SCR_SPRL and the gallery's own, each with its formula and description") {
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
        for (const std::string_view program : {"SPIRAL:", "SCR_SPRL:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(spirals->description().starts_with(program));
            check_glyphs(hud, spirals->math_formula());
            check_glyphs(hud, spirals->description());
            formulas.emplace(spirals->math_formula());
            descriptions.emplace(spirals->description());
            step(*spirals, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 3);
        CHECK(descriptions.size() == 3);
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
        run.press(SDL_SCANCODE_SPACE);
        run.press(SDL_SCANCODE_SPACE);          // the gallery's own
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

/// A RETRO program made to look at: its frames counted, each finding the screen cleared.
class probe_retro final : public demoscene::retro_program {
public:
    int frames = 0;
    bool cleared = true;

private:
    void frame() override {
        WITH_PIXELS(screen(), px) {
            cleared = cleared && px.row(0)[0] == 0 && px.row(239)[319] == 0;
            px.row(0)[0] = 7;
            px.row(239)[319] = 7;
        }
        ++frames;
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

    TEST_CASE("a RETRO program draws 60 frames a second, on a screen cleared before each") {
        launcher_run run({});                   // the screen needs the application
        probe_retro program;
        step(program, 0.1f);
        CHECK(program.frames == 6);
        step(program, 1.0f);
        CHECK(program.frames == 14);
        CHECK(program.cleared);
    }

    TEST_CASE("Space cycles metaballs.cpp, blobs.cpp and the gallery's own, each with its formula and description") {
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
        for (const std::string_view program : {"metaballs.cpp:", "blobs.cpp:", "The gallery's own"}) {
            CAPTURE(program);
            CHECK(balls->description().starts_with(program));
            check_glyphs(hud, balls->math_formula());
            check_glyphs(hud, balls->description());
            formulas.emplace(balls->math_formula());
            descriptions.emplace(balls->description());
            step(*balls, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(formulas.size() == 3);
        CHECK(descriptions.size() == 3);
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
        run.press(SDL_SCANCODE_SPACE);
        run.press(SDL_SCANCODE_SPACE);          // the gallery's own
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
